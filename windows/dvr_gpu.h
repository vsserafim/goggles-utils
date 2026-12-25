// dvr_gpu.h: the enhanced image of the DVR, computed on the graphics card with Direct3D 11. The fields go in,
// one by one, and the full frames come out, one per field and in the same order. The passes are those of dvr_gpu.hlsl:
//
//   1. each field becomes a frame, with a first guess of the missing lines;
//   2. the noise is measured, from what changes between a field and the next one of the same lines;
//   3. the frame adds up the lines of the 4 nearest neighbors, moved into place by the motion, and from it and
//      from the others improved the same way comes a second sum, with 10 neighbors;
//   4. what the sum erased and was not noise comes back, so that the texture is not lost;
//   5. the remaining noise is cleaned where the image is smooth, and the sharpness and the contrast are enhanced.

#pragma once

#include "language.h"

#include <d3d11_1.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "dvr_gpu_steps.h"  // from build.ps1: the passes of dvr_gpu.hlsl, compiled

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace dvr {

template <class T>
using Com = Microsoft::WRL::ComPtr<T>;

class Melhorador {
public:
    static constexpr int NA_FILA = 64;

    enum Ate { SOMA, LIMPEZA, TUDO } ate = TUDO;  // up to which pass to go: the network of dvr_ai.h wants the image before the sharpness and the contrast

    Melhorador(int largura, int altura_do_campo) : l_(largura), a_(2 * altura_do_campo) {
        abrir_a_placa();
        criar_passos();
        criar_texturas();
    }

    const std::string& placa() const { return nome_; }

    // A field in 4:2:0, with the three planes one after the other. emprestado (borrowed): the lines are not real,
    // because they are those of another field shifted half a line.
    void entrar(const uint8_t* campo, bool de_baixo, bool emprestado) {
        const int f = fatia(entraram_), h = a_ / 2;
        marcar(de_baixo_, f, de_baixo);
        marcar(emprestado_, f, emprestado);
        contexto_->UpdateSubresource(campo_y_.t.Get(), f, nullptr, campo, l_, 0);
        const uint8_t *u = campo + (size_t)l_ * h, *v = u + (size_t)l_ * h / 4;
        cor_.resize((size_t)l_ * h / 2);
        for (size_t i = 0; i < cor_.size() / 2; i++) {
            cor_[2 * i] = u[i];
            cor_[2 * i + 1] = v[i];
        }
        contexto_->UpdateSubresource(campo_c_.t.Get(), f, nullptr, cor_.data(), l_, 0);
        entraram_++;
        andar(false);
    }

    // No more are coming: the remaining ones all come out.
    void acabar() { andar(true); }

    // The next finished frame, in 4:2:0; false if there is none yet.
    bool sair(std::vector<uint8_t>& quadro) {
        if (lidos_ == prontos_ || (!acabou_ && prontos_ - lidos_ < NAS_SAIDAS)) return false;
        ler_saida(quadro);
        return true;
    }

private:
    static constexpr int PERTO = 2, LONGE = 5;  // how many neighbors on each side, in the first sum and in the second
    static constexpr int MEDEM = 24;            // the noise comes from the fields up to this many before and after
    static constexpr int NIVEIS = 4;            // of the flow: from half size to one sixteenth
    static constexpr float SEMELHANCA = 0.8f, DISTANCIA = 0.15f;  // of the weight of a neighbor: per standard deviation of the noise, and per field of distance
    static constexpr int FAIXAS = 8, DEGRAUS = 256, NAS_SAIDAS = 4;

    struct Textura {
        Com<ID3D11Texture2D> t;
        Com<ID3D11ShaderResourceView> le;
        Com<ID3D11UnorderedAccessView> grava;
        int l = 0, a = 0;
    };

    struct Constantes {  // the cbuffer of dvr_gpu.hlsl
        int32_t tam[2], k, vizinhos;
        int32_t viz[16];
        uint32_t de_baixo[4], emprestado[4];
        float ruido[8];
        float direcao[2], sigma, ganho;
        int32_t nivel, primeiro;
        float forca, livre;
    };

    struct Passo {
        Com<ID3D11ComputeShader> s;
    };

    int l_, a_;
    std::string nome_;
    Com<ID3D11Device> aparelho_;
    Com<ID3D11DeviceContext> contexto_;
    Com<ID3D11Buffer> constantes_, contagem_, contagens_[NA_FILA];
    Com<ID3D11UnorderedAccessView> contagem_grava_;
    Com<ID3D11SamplerState> suave_;
    Passo inicial_, borrar_, reduzir_, inclinar_, procurar_, espalhar_, adensar_, escrever_equacoes_, resolver_, medir_, comparar_, juntar_, juntar_cor_, devolver_, devolver_cor_, quadrados_,
        limpar_, mediana_, tirar_pontos_, acabar_, acabar_cor_;

    Textura campo_y_, campo_c_;
    struct Etapa {  // the frames of one of the two stages, in the queue
        Textura y, liso, nivel[NIVEIS];
    } palpite_, primeira_;
    Textura palpite_c_;
    Textura molde_[NIVEIS], retalhos_[NIVEIS][2], fluxo_[NIVEIS], refino_[NIVEIS], equacoes_[NIVEIS][2], dif_[2];
    Textura y_[4], par_[2], volta_[2], c_[2], larga_[2], sai_y_, sai_u_, sai_v_;
    struct Saida {
        Com<ID3D11Texture2D> y, u, v;
    } saidas_[NAS_SAIDAS + 1];

    std::vector<uint8_t> cor_;
    Constantes c_atual_ = {};
    std::array<uint32_t, 4> de_baixo_{}, emprestado_{};
    std::array<std::array<float, FAIXAS>, NA_FILA> medidas_{};  // the noise that each field showed; negative: it could not be seen
    std::array<float, FAIXAS> ruido_{};
    int64_t entraram_ = 0, palpites_ = 0, medidos_ = 0, lidas_as_medidas_ = 0, primeiras_ = 0, prontos_ = 0, lidos_ = 0;
    bool acabou_ = false;

    static int fatia(int64_t n) { return (int)(n % NA_FILA); }
    static void marcar(std::array<uint32_t, 4>& b, int f, bool sim) { b[f >> 5] = (b[f >> 5] & ~(1u << (f & 31))) | ((uint32_t)sim << (f & 31)); }

    static constexpr const char* SEM_MEMORIA = N_("the graphics card is out of memory (0x%08lx)");
    static constexpr const char* SEM_RESPOSTA = N_("the graphics card did not respond (0x%08lx)");

    // falha is the whole sentence, with a place for the Direct3D code.
    static void ou_falhar(HRESULT hr, const char* falha) {
        if (FAILED(hr)) throw std::runtime_error(formatar(tr(falha), (unsigned long)hr));
    }

    // --- What is created once ---

    void abrir_a_placa() {
        Com<IDXGIFactory1> fabrica;
        Com<IDXGIAdapter1> escolhida;
        ou_falhar(CreateDXGIFactory1(IID_PPV_ARGS(&fabrica)), N_("the graphics card could not be found (0x%08lx)"));
        Com<IDXGIFactory6> nova;
        if (SUCCEEDED(fabrica.As(&nova))) nova->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&escolhida));
        if (!escolhida) fabrica->EnumAdapters1(0, &escolhida);
        DXGI_ADAPTER_DESC1 d = {};
        if (escolhida) escolhida->GetDesc1(&d);
        if (!escolhida || (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) throw std::runtime_error(tr("this PC has no graphics card with Direct3D 11"));
        nome_ = utf8(d.Description);
        const D3D_FEATURE_LEVEL nivel = D3D_FEATURE_LEVEL_11_0;
        ou_falhar(D3D11CreateDevice(escolhida.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_SINGLETHREADED, &nivel, 1, D3D11_SDK_VERSION,
                                    &aparelho_, nullptr, &contexto_),
                  N_("the graphics card did not open Direct3D 11 (0x%08lx)"));
    }

    template <size_t N>
    void criar(Passo& p, const BYTE (&codigo)[N]) {
        ou_falhar(aparelho_->CreateComputeShader(codigo, N, nullptr, &p.s), N_("the graphics card did not accept one of the steps (0x%08lx)"));
    }

    void criar_passos() {
        criar(inicial_, passo_inicial);
        criar(borrar_, passo_borrar);
        criar(reduzir_, passo_reduzir);
        criar(inclinar_, passo_inclinar);
        criar(procurar_, passo_procurar);
        criar(espalhar_, passo_espalhar);
        criar(adensar_, passo_adensar);
        criar(escrever_equacoes_, passo_escrever_equacoes);
        criar(resolver_, passo_resolver);
        criar(medir_, passo_medir);
        criar(comparar_, passo_comparar);
        criar(juntar_, passo_juntar);
        criar(juntar_cor_, passo_juntar_cor);
        criar(devolver_, passo_devolver);
        criar(devolver_cor_, passo_devolver_cor);
        criar(quadrados_, passo_quadrados);
        criar(limpar_, passo_limpar);
        criar(mediana_, passo_mediana);
        criar(tirar_pontos_, passo_tirar_pontos);
        criar(acabar_, passo_acabar);
        criar(acabar_cor_, passo_acabar_cor);

        D3D11_BUFFER_DESC b = {sizeof(Constantes), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
        ou_falhar(aparelho_->CreateBuffer(&b, nullptr, &constantes_), SEM_MEMORIA);
        b = {FAIXAS * DEGRAUS * 4, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS, 0};
        ou_falhar(aparelho_->CreateBuffer(&b, nullptr, &contagem_), SEM_MEMORIA);
        D3D11_UNORDERED_ACCESS_VIEW_DESC v = {DXGI_FORMAT_R32_TYPELESS, D3D11_UAV_DIMENSION_BUFFER, {}};
        v.Buffer = {0, FAIXAS * DEGRAUS, D3D11_BUFFER_UAV_FLAG_RAW};
        ou_falhar(aparelho_->CreateUnorderedAccessView(contagem_.Get(), &v, &contagem_grava_), SEM_MEMORIA);
        b = {FAIXAS * DEGRAUS * 4, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0};
        for (auto& x : contagens_) ou_falhar(aparelho_->CreateBuffer(&b, nullptr, &x), SEM_MEMORIA);
        D3D11_SAMPLER_DESC s = {};
        s.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        s.MaxLOD = D3D11_FLOAT32_MAX;
        ou_falhar(aparelho_->CreateSamplerState(&s, &suave_), SEM_MEMORIA);
    }

    Textura textura(int l, int a, int fatias, DXGI_FORMAT f, bool grava = true) {
        Textura t;
        t.l = l;
        t.a = a;
        const D3D11_TEXTURE2D_DESC d = {(UINT)l, (UINT)a, 1, (UINT)fatias, f, {1, 0}, D3D11_USAGE_DEFAULT,
                                        (UINT)(D3D11_BIND_SHADER_RESOURCE | (grava ? D3D11_BIND_UNORDERED_ACCESS : 0)), 0, 0};
        ou_falhar(aparelho_->CreateTexture2D(&d, nullptr, &t.t), SEM_MEMORIA);
        const CD3D11_SHADER_RESOURCE_VIEW_DESC s(D3D11_SRV_DIMENSION_TEXTURE2DARRAY, f, 0, 1, 0, fatias);
        ou_falhar(aparelho_->CreateShaderResourceView(t.t.Get(), &s, &t.le), SEM_MEMORIA);
        const CD3D11_UNORDERED_ACCESS_VIEW_DESC u(D3D11_UAV_DIMENSION_TEXTURE2DARRAY, f, 0, 0, fatias);
        if (grava) ou_falhar(aparelho_->CreateUnorderedAccessView(t.t.Get(), &u, &t.grava), SEM_MEMORIA);
        return t;
    }

    void criar_texturas() {
        constexpr DXGI_FORMAT UM = DXGI_FORMAT_R16_FLOAT, DOIS = DXGI_FORMAT_R16G16_FLOAT, QUATRO = DXGI_FORMAT_R16G16B16A16_FLOAT, BYTE_ = DXGI_FORMAT_R8_UNORM;
        const int lc = l_ / 2, ac = a_ / 2;
        campo_y_ = textura(l_, ac, NA_FILA, BYTE_, false);
        campo_c_ = textura(lc, ac / 2, NA_FILA, DXGI_FORMAT_R8G8_UNORM, false);
        for (Etapa* e : {&palpite_, &primeira_}) {
            e->y = textura(l_, a_, NA_FILA, UM);
            e->liso = textura(l_, a_, NA_FILA, UM);
            for (int n = 0; n < NIVEIS; n++) e->nivel[n] = textura(reduzido(l_, n + 1), reduzido(a_, n + 1), NA_FILA, UM);
        }
        palpite_c_ = textura(lc, ac, NA_FILA, DOIS);
        for (int n = 0; n < NIVEIS; n++) {
            const int l = reduzido(l_, n + 1), a = reduzido(a_, n + 1);
            molde_[n] = textura(l, a, 1, QUATRO);
            for (Textura& r : retalhos_[n]) r = textura((l + 3) / 4, (a + 3) / 4, 2 * LONGE, QUATRO);
            fluxo_[n] = textura(l, a, 2 * LONGE, DOIS);
            refino_[n] = textura(l, a, 2 * LONGE, DOIS);
            equacoes_[n][0] = textura(l, a, 2 * LONGE, QUATRO);
            equacoes_[n][1] = textura(l, a, 2 * LONGE, DOIS);
        }
        for (Textura& t : dif_) t = textura(l_, a_, 2 * LONGE, UM);
        for (Textura& t : y_) t = textura(l_, a_, 1, UM);
        for (Textura& t : par_) t = textura(l_, a_, 1, DOIS);
        for (Textura& t : volta_) t = textura(l_, a_, 1, UM);
        for (Textura& t : c_) t = textura(lc, ac, 1, DOIS);
        for (Textura& t : larga_) t = textura(l_, a_, 1, DXGI_FORMAT_R32G32_FLOAT);  // the squares do not fit in 16 bits
        sai_y_ = textura(l_, a_, 1, BYTE_);
        sai_u_ = textura(lc, ac, 1, BYTE_);
        sai_v_ = textura(lc, ac, 1, BYTE_);
        for (Saida& s : saidas_)
            for (const auto& [t, l, a] : {std::tuple{s.y.GetAddressOf(), l_, a_}, {s.u.GetAddressOf(), lc, ac}, {s.v.GetAddressOf(), lc, ac}}) {
                const D3D11_TEXTURE2D_DESC d = {(UINT)l, (UINT)a, 1, 1, BYTE_, {1, 0}, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0};
                ou_falhar(aparelho_->CreateTexture2D(&d, nullptr, t), SEM_MEMORIA);
            }
    }

    static int reduzido(int n, int vezes) { return std::max(1, (n + (1 << vezes) - 1) >> vezes); }

    // --- A pass ---

    void rodar(const Passo& p, int l, int a, int fatias, std::initializer_list<const Textura*> le, std::initializer_list<const Textura*> grava, int grupo = 8) {
        c_atual_.tam[0] = l;
        c_atual_.tam[1] = a;
        std::copy(de_baixo_.begin(), de_baixo_.end(), c_atual_.de_baixo);
        std::copy(emprestado_.begin(), emprestado_.end(), c_atual_.emprestado);
        std::copy(ruido_.begin(), ruido_.end(), c_atual_.ruido);
        contexto_->UpdateSubresource(constantes_.Get(), 0, nullptr, &c_atual_, 0, 0);
        ID3D11ShaderResourceView* s[8] = {};
        ID3D11UnorderedAccessView* u[2] = {};
        size_t n = 0;
        for (const Textura* t : le) s[n++] = t ? t->le.Get() : nullptr;
        n = 0;
        for (const Textura* t : grava) u[n++] = t->grava.Get();
        if (!n) u[0] = contagem_grava_.Get();
        contexto_->CSSetShader(p.s.Get(), nullptr, 0);
        contexto_->CSSetConstantBuffers(0, 1, constantes_.GetAddressOf());
        contexto_->CSSetSamplers(0, 1, suave_.GetAddressOf());
        contexto_->CSSetUnorderedAccessViews(0, 2, u, nullptr);
        contexto_->CSSetShaderResources(0, 8, s);
        contexto_->Dispatch((l + grupo - 1) / grupo, (a + grupo - 1) / grupo, fatias);
        ID3D11ShaderResourceView* sem_s[8] = {};
        ID3D11UnorderedAccessView* sem_u[2] = {};
        contexto_->CSSetShaderResources(0, 8, sem_s);
        contexto_->CSSetUnorderedAccessViews(0, 2, sem_u, nullptr);
    }

    // A slice of one texture blurred into another; fatias > 0: the first ones of one into the same ones of the other.
    void borrar(const Textura& de, const Textura& meio, const Textura& para, float sigma, int f_de = 0, int f_para = 0, int fatias = 0) {
        c_atual_.sigma = sigma;
        c_atual_.ganho = 1;
        c_atual_.vizinhos = fatias;
        c_atual_.direcao[0] = 1;
        c_atual_.direcao[1] = 0;
        c_atual_.nivel = f_de;
        c_atual_.primeiro = 0;
        rodar(borrar_, de.l, de.a, std::max(1, fatias), {&de}, {&meio});
        std::swap(c_atual_.direcao[0], c_atual_.direcao[1]);
        c_atual_.nivel = 0;
        c_atual_.primeiro = f_para;
        rodar(borrar_, de.l, de.a, std::max(1, fatias), {&meio}, {&para});
    }

    // --- The queue ---

    void andar(bool fim) {
        acabou_ = fim;
        const int64_t n = entraram_;
        for (; palpites_ < n && (fim || palpites_ + 2 < n); palpites_++) dar_palpite(palpites_, n);
        for (; medidos_ < palpites_ && (fim || medidos_ + 2 < palpites_); medidos_++) medir_ruido(medidos_, palpites_);
        for (; primeiras_ < medidos_ && (fim || primeiras_ + MEDEM < medidos_); primeiras_++) {
            escolher_ruido(primeiras_);
            somar_perto(primeiras_, palpites_);
        }
        for (; prontos_ < primeiras_ && (fim || prontos_ + LONGE < primeiras_); prontos_++) {
            if (prontos_ - lidos_ >= NAS_SAIDAS + 1) break;  // the caller has to take out the finished ones
            escolher_ruido(prontos_);
            somar_longe(prontos_, primeiras_);
        }
    }

    void dar_palpite(int64_t n, int64_t ha) {
        c_atual_.k = fatia(n);
        const auto campo = [&](int64_t i, int64_t senao) { return i >= 0 && i < ha ? fatia(i) : fatia(senao); };
        const int64_t antes = n > 0 ? n - 1 : std::min(n + 1, ha - 1), depois = n + 1 < ha ? n + 1 : std::max<int64_t>(n - 1, 0);
        c_atual_.viz[0] = campo(n - 2, n);
        c_atual_.viz[1] = fatia(antes);
        c_atual_.viz[2] = fatia(depois);
        c_atual_.viz[3] = campo(n + 2, n);
        rodar(inicial_, l_, a_, 1, {&campo_y_}, {&palpite_.y});
        rodar(inicial_, l_ / 2, a_ / 2, 1, {&campo_c_}, {&palpite_c_});
        preparar(palpite_, n, 1.4f);
    }

    // What the sums and the flow search read from a frame.
    void preparar(const Etapa& e, int64_t n, float sigma) {
        borrar(e.y, y_[0], e.liso, 1.2f, fatia(n), fatia(n));
        borrar(e.y, y_[0], y_[1], sigma, fatia(n), 0);
        c_atual_.k = fatia(n);
        c_atual_.nivel = 0;
        rodar(reduzir_, e.nivel[0].l, e.nivel[0].a, 1, {&y_[1]}, {&e.nivel[0]});
        c_atual_.nivel = fatia(n);
        for (int i = 1; i < NIVEIS; i++) rodar(reduzir_, e.nivel[i].l, e.nivel[i].a, 1, {&e.nivel[i - 1]}, {&e.nivel[i]});
    }

    // The path of each pixel of frame n to each of the neighbors already set in the constants.
    void achar_fluxo(const Etapa& e, int64_t n, int vizinhos) {
        c_atual_.k = fatia(n);
        c_atual_.vizinhos = vizinhos;
        for (int i = NIVEIS - 1; i >= 0; i--) {
            const Textura *a = &retalhos_[i][0], *b = &retalhos_[i][1];
            rodar(inclinar_, molde_[i].l, molde_[i].a, 1, {&e.nivel[i]}, {&molde_[i]});
            c_atual_.primeiro = i == NIVEIS - 1;
            rodar(procurar_, a->l, a->a, vizinhos, {&e.nivel[i], c_atual_.primeiro ? nullptr : &fluxo_[i + 1], &molde_[i]}, {a}, 4);
            for (const int longe : {2, 1}) {
                c_atual_.nivel = longe;
                rodar(espalhar_, a->l, a->a, vizinhos, {&e.nivel[i], a, &molde_[i]}, {b}, 4);
                std::swap(a, b);
            }
            const int l = fluxo_[i].l, al = fluxo_[i].a;
            rodar(adensar_, l, al, vizinhos, {&e.nivel[i], a}, {&fluxo_[i]});
            rodar(escrever_equacoes_, l, al, vizinhos, {&e.nivel[i], &fluxo_[i]}, {&equacoes_[i][0], &equacoes_[i][1]});
            c_atual_.forca = 30;  // how much the flow resists changing between neighbors
            for (int v = 0; v < 12; v++)  // even, to end in fluxo_
                rodar(resolver_, l, al, vizinhos, {nullptr, v % 2 ? &refino_[i] : &fluxo_[i], &equacoes_[i][0], &equacoes_[i][1]}, {v % 2 ? &fluxo_[i] : &refino_[i]});
        }
    }

    void medir_ruido(int64_t n, int64_t ha) {
        const int64_t outro = n + 2 < ha ? n + 2 : n - 2;  // the nearest one of the same lines, if the order was not broken
        const UINT zeros[4] = {};
        contexto_->ClearUnorderedAccessViewUint(contagem_grava_.Get(), zeros);
        if (outro >= 0) {
            c_atual_.viz[0] = fatia(outro);
            achar_fluxo(palpite_, n, 1);
            rodar(medir_, l_, a_ / 2, 1, {&campo_y_, &fluxo_[0], &palpite_.liso}, {});
        }
        contexto_->CopyResource(contagens_[fatia(n)].Get(), contagem_.Get());
    }

    void ler_medida(int64_t n) {
        std::array<float, FAIXAS>& m = medidas_[fatia(n)];
        m.fill(-1);
        ID3D11Buffer* b = contagens_[fatia(n)].Get();
        D3D11_MAPPED_SUBRESOURCE x;
        ou_falhar(contexto_->Map(b, 0, D3D11_MAP_READ, 0, &x), SEM_RESPOSTA);
        for (int f = 0; f < FAIXAS; f++) {
            const uint32_t* c = (const uint32_t*)x.pData + f * DEGRAUS;
            uint32_t total = 0, soma = 0;
            for (int i = 0; i < DEGRAUS; i++) total += c[i];
            if (total <= 400) continue;
            const float alvo = 0.4f * total;
            for (int i = 0; i < DEGRAUS; i++) {
                if (soma + c[i] >= alvo) {  // from the 40th percentile to the standard deviation, and from the difference of two fields to that of one
                    m[f] = std::max(0.f, i - 0.5f + (alvo - soma) / c[i]) / 4 / 0.524f / 1.35f;
                    break;
                }
                soma += c[i];
            }
        }
        contexto_->Unmap(b, 0);
    }

    // The noise that applies to frame n: the lowest quarter of what the fields around it showed.
    void escolher_ruido(int64_t n) {
        const int64_t de = std::max<int64_t>(0, n - MEDEM), fim = std::min(medidos_, n + MEDEM);
        for (; lidas_as_medidas_ < fim; lidas_as_medidas_++) ler_medida(lidas_as_medidas_);
        std::array<float, FAIXAS> r;
        for (int f = 0; f < FAIXAS; f++) {
            float v[2 * MEDEM];
            size_t ha = 0;
            for (int64_t i = de; i < fim; i++)
                if (const float m = medidas_[fatia(i)][f]; m >= 0) v[ha++] = m;
            std::sort(v, v + ha);
            r[f] = ha ? v[ha / 4] : -1;
        }
        for (int f = 0; f < FAIXAS; f++) {  // a brightness band that did not show up gets a value between its neighbors
            int antes = f, depois = f;
            while (antes >= 0 && r[antes] < 0) antes--;
            while (depois < FAIXAS && r[depois] < 0) depois++;
            const float a = antes >= 0 ? r[antes] : depois < FAIXAS ? r[depois] : 5, d = depois < FAIXAS ? r[depois] : a;
            const float onde = depois > antes ? float(f - antes) / (depois - antes) : 0;
            ruido_[f] = std::clamp(a + (d - a) * onde, 0.8f, 14.f);
        }
    }

    int por_vizinhos(int64_t n, int64_t ha, int raio) {
        int q = 0;
        for (int64_t j = std::max<int64_t>(0, n - raio); j < std::min(ha, n + raio + 1); j++)
            if (j != n) c_atual_.viz[q++] = fatia(j);
        return q;
    }

    // The average of the frame with its neighbors in y_[2], what the sum erased in par_[0], and the differences in dif_[1].
    void juntar(const Etapa& e, int64_t n, int vizinhos) {
        achar_fluxo(e, n, vizinhos);
        rodar(comparar_, l_, a_, vizinhos, {nullptr, &fluxo_[0], &e.liso}, {&dif_[1]});
        borrar(dif_[1], dif_[0], dif_[1], 1.6f, 0, 0, vizinhos);
        c_atual_.k = fatia(n);
        c_atual_.vizinhos = vizinhos;
        c_atual_.forca = SEMELHANCA;
        c_atual_.livre = DISTANCIA;
        rodar(juntar_, l_, a_, 1, {nullptr, &fluxo_[0], &e.liso, &dif_[1], &palpite_.y}, {&y_[2], &par_[0]});
        borrar(par_[0], par_[1], par_[0], 1.8f);
        c_atual_.k = fatia(n);
        c_atual_.vizinhos = vizinhos;
    }

    float ruido_medio(int faixas) const {
        float s = 0;
        for (int i = 0; i < faixas; i++) s += ruido_[i];
        return s / faixas;
    }

    void somar_perto(int64_t n, int64_t ha) {
        juntar(palpite_, n, por_vizinhos(n, ha, PERTO));
        c_atual_.nivel = fatia(n);
        rodar(devolver_, l_, a_, 1, {nullptr, nullptr, &palpite_.liso, nullptr, &palpite_.y, &y_[2], &par_[0]}, {&primeira_.y, &volta_[0]});
        preparar(primeira_, n, 0.8f + ruido_medio(FAIXAS) / 8);
    }

    void somar_longe(int64_t n, int64_t ha) {
        const int vizinhos = por_vizinhos(n, ha, LONGE), lc = l_ / 2, ac = a_ / 2;
        juntar(primeira_, n, vizinhos);
        c_atual_.nivel = 0;
        rodar(devolver_, l_, a_, 1, {nullptr, nullptr, &primeira_.liso, nullptr, &palpite_.y, &y_[2], &par_[0]}, {&y_[3], &volta_[0]});
        c_atual_.forca = SEMELHANCA;
        c_atual_.livre = DISTANCIA;
        rodar(juntar_cor_, lc, ac, 1, {nullptr, &fluxo_[0], &primeira_.liso, &dif_[1], &palpite_c_}, {&c_[0]});
        rodar(devolver_cor_, lc, ac, 1, {nullptr, nullptr, nullptr, nullptr, &palpite_c_, &c_[0], &volta_[0]}, {&c_[1]});
        acabar_quadro();
        const Saida& s = saidas_[prontos_ % std::size(saidas_)];
        contexto_->CopyResource(s.y.Get(), sai_y_.t.Get());
        contexto_->CopyResource(s.u.Get(), sai_u_.t.Get());
        contexto_->CopyResource(s.v.Get(), sai_v_.t.Get());
        contexto_->Flush();
    }

    void acabar_quadro() {  // from y_[3] and c_[1] to the output textures
        const int lc = l_ / 2, ac = a_ / 2;
        const float escuro = ruido_medio(4), realce = ate == TUDO ? 1.f : 0.f;
        borrar(volta_[0], volta_[1], volta_[0], 2);
        rodar(quadrados_, l_, a_, 1, {&y_[3]}, {&larga_[0]});
        borrar(larga_[0], larga_[1], larga_[0], 2.5f);
        c_atual_.forca = std::clamp(0.9f * escuro, 1.5f, 7.f);
        rodar(limpar_, l_, a_, 1, {&y_[3], &larga_[0], &volta_[0]}, {&y_[0]});
        rodar(mediana_, l_, a_, 1, {&y_[0]}, {&larga_[0]});
        rodar(mediana_, l_, a_, 1, {&y_[0]}, {&y_[1]});
        borrar(larga_[0], larga_[1], larga_[0], 3);
        rodar(tirar_pontos_, l_, a_, 1, {&y_[0], &larga_[0], &y_[1]}, {&y_[2]});
        borrar(y_[2], y_[0], y_[1], 1.1f);
        c_atual_.forca = realce;
        rodar(acabar_, l_, a_, 1, {ate == SOMA ? &y_[3] : &y_[2], &y_[1]}, {&sai_y_});
        const Textura* cor = &c_[1];
        if (const float sigma = std::min(0.9f, (escuro - 1.5f) * 0.6f); sigma > 0.3f) borrar(c_[1], c_[0], c_[1], sigma);
        c_atual_.forca = realce;
        rodar(acabar_cor_, lc, ac, 1, {cor}, {&sai_u_, &sai_v_});
    }

    void ler_saida(std::vector<uint8_t>& quadro) {
        quadro.resize((size_t)l_ * a_ * 3 / 2);
        const Saida& s = saidas_[lidos_ % std::size(saidas_)];
        uint8_t* para = quadro.data();
        for (const auto& [t, l, a] : {std::tuple{s.y.Get(), l_, a_}, {s.u.Get(), l_ / 2, a_ / 2}, {s.v.Get(), l_ / 2, a_ / 2}}) {
            D3D11_MAPPED_SUBRESOURCE x;
            ou_falhar(contexto_->Map(t, 0, D3D11_MAP_READ, 0, &x), SEM_RESPOSTA);
            for (int y = 0; y < a; y++, para += l) memcpy(para, (const uint8_t*)x.pData + (size_t)y * x.RowPitch, l);
            contexto_->Unmap(t, 0);
        }
        lidos_++;
        andar(acabou_);
    }
};

}  // namespace dvr
