// dvr_ai.h: the neural network that doubles the size of the DVR image, from 640x480 to 1280x960, on the graphics
// card. It is realesr-general-x4v3, from Real-ESRGAN, BSD-3 license: 34 convolutions of 3x3 with 64 channels, with
// the last one already reduced from four times the size to two. DirectML, from Windows, runs it, and uses the
// convolutions of the driver of the card, if it has them. One operation at a time: the one in Windows 10 does not
// accept a graph. What goes into the network and what is done with its output are in dvr_ai.hlsl.

#pragma once

#include "language.h"

#define DML_TARGET_VERSION 0x1000  // the one in Windows 10
#include <DirectML.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include "dvr_ai_steps.h"  // from build.ps1: the passes of dvr_ai.hlsl, compiled

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")

namespace dvr {

class Ampliador {
public:
    // The weights: of each convolution, the kernel, the bias and, except in the last, the slope of the PReLU, in 16 bits.
    Ampliador(int largura, int altura, const std::wstring& pesos) : l_(largura), a_(altura) {
        if (l_ % 8 || a_ % 8) throw std::runtime_error(formatar(tr("the AI does not take a %dx%d image"), l_, a_));
        abrir_a_placa();
        // In half precision the network runs three times faster on NVIDIA; but not every card gets the math right.
        for (const bool meia : {true, false}) {
            carregar(pesos, meia);
            gravar_comandos();
            if (acerta()) return;
        }
        throw std::runtime_error(tr("the graphics card gets the AI math wrong"));
    }

    ~Ampliador() {
        if (cerca_) esperar(enviados_);
        if (evento_) CloseHandle(evento_);
    }

    Ampliador(const Ampliador&) = delete;
    Ampliador& operator=(const Ampliador&) = delete;

    // A frame in 4:2:0. Before each one, the caller takes out the ones that are ready.
    void entrar(const std::vector<uint8_t>& quadro) {
        Vez& v = vezes_[enviados_ % NO_AR];
        memcpy(v.para_entrar, quadro.data(), quadro.size());
        ID3D12CommandList* l[] = {v.comandos.Get()};
        fila_->ExecuteCommandLists(1, l);
        ou_falhar(fila_->Signal(cerca_.Get(), ++enviados_), N_("the graphics card did not accept a frame from the AI (0x%08lx)"));
    }

    void acabar() { acabou_ = true; }

    // The next frame, at twice the size; false if it is too early for it.
    bool sair(std::vector<uint8_t>& quadro) {
        if (lidos_ == enviados_ || (!acabou_ && enviados_ - lidos_ < NO_AR)) return false;
        esperar(lidos_ + 1);
        const Vez& v = vezes_[lidos_ % NO_AR];
        quadro.assign(v.do_que_saiu, v.do_que_saiu + (size_t)l_ * a_ * 6);
        lidos_++;
        return true;
    }

private:
    template <class T>
    using Com = Microsoft::WRL::ComPtr<T>;
    using Pedaco = DML_BUFFER_BINDING;
    static constexpr int CAMADAS = 34, NO_AR = 3;
    static constexpr UINT CANAIS = 64, PLANOS = 12;

    struct Operacao {
        Com<IDMLCompiledOperator> o;
        DML_BINDING_PROPERTIES pede = {};
    };
    struct Vez {
        Com<ID3D12CommandAllocator> memoria;
        Com<ID3D12GraphicsCommandList> comandos;
        Com<ID3D12Resource> entra, sai;
        uint8_t *para_entrar = nullptr, *do_que_saiu = nullptr;
    };

    int l_, a_;
    Com<ID3D12Device> aparelho_;
    Com<IDMLDevice> dml_;
    Com<IDMLCommandRecorder> gravador_;
    Com<ID3D12CommandQueue> fila_;
    Com<ID3D12Fence> cerca_;
    HANDLE evento_ = nullptr;
    Com<ID3D12DescriptorHeap> descritores_;
    UINT passo_do_descritor_ = 0, descritores_usados_ = 0;
    Com<ID3D12RootSignature> assinatura_;
    Com<ID3D12PipelineState> entrar_, abrir_, fechar_;
    Operacao primeira_, do_meio_, ultima_, prelu_;
    std::vector<Com<ID3D12Resource>> nucleos_, inclinacoes_;
    std::vector<Com<IDMLBindingTable>> mesas_;
    Com<ID3D12Resource> quadro_, rgb_, x_, y_, largo_, pronto_, rascunho_;
    Vez vezes_[NO_AR];
    uint64_t enviados_ = 0, lidos_ = 0;
    bool meia_ = true;
    bool acabou_ = false;

    static constexpr const char* SEM_PLACA = N_("the AI could not reach the graphics card (0x%08lx)");
    static constexpr const char* SEM_DIRECTML = N_("the AI could not open DirectML on the graphics card (0x%08lx)");
    static constexpr const char* SEM_FILA = N_("the AI could not open its queue on the graphics card (0x%08lx)");
    static constexpr const char* SEM_MEMORIA = N_("the AI found no memory on the graphics card (0x%08lx)");
    static constexpr const char* PASSO_RECUSADO = N_("the graphics card did not accept one of the AI steps (0x%08lx)");
    static constexpr const char* REDE_RECUSADA = N_("the graphics card did not accept the AI neural network (0x%08lx)");
    static constexpr const char* REDE_DESLIGADA = N_("the AI could not start its neural network on the graphics card (0x%08lx)");
    static constexpr const char* PESOS_RECUSADOS = N_("the graphics card did not accept the AI weights (0x%08lx)");

    // falha is the whole sentence, with a place for the Direct3D or DirectML code.
    void ou_falhar(HRESULT hr, const char* falha) const {
        if (SUCCEEDED(hr)) return;
        const HRESULT caiu = aparelho_ ? aparelho_->GetDeviceRemovedReason() : S_OK;
        throw std::runtime_error(formatar(tr(falha), (unsigned long)(FAILED(caiu) ? caiu : hr)));
    }

    void esperar(uint64_t n) const {
        if (cerca_->GetCompletedValue() >= n) return;
        cerca_->SetEventOnCompletion(n, evento_);
        WaitForSingleObject(evento_, INFINITE);
        if (FAILED(aparelho_->GetDeviceRemovedReason()))  // once removed, the card reports everything as finished
            throw std::runtime_error(tr("the graphics card could not handle the AI: choose the Enhanced image"));
    }

    void abrir_a_placa() {
        Com<IDXGIFactory6> fabrica;
        Com<IDXGIAdapter1> placa;
        ou_falhar(CreateDXGIFactory1(IID_PPV_ARGS(&fabrica)), SEM_PLACA);
        ou_falhar(fabrica->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&placa)), SEM_PLACA);
        ou_falhar(D3D12CreateDevice(placa.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&aparelho_)), N_("the AI could not open Direct3D 12 on the graphics card (0x%08lx)"));
        const HMODULE m = LoadLibraryExW(L"DirectML.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        const auto criar = m ? (HRESULT(WINAPI*)(ID3D12Device*, DML_CREATE_DEVICE_FLAGS, REFIID, void**))(void*)GetProcAddress(m, "DMLCreateDevice") : nullptr;
        if (!criar) throw std::runtime_error(tr("this Windows does not have DirectML, which the AI needs"));
        ou_falhar(criar(aparelho_.Get(), DML_CREATE_DEVICE_FLAG_NONE, IID_PPV_ARGS(&dml_)), SEM_DIRECTML);
        ou_falhar(dml_->CreateCommandRecorder(IID_PPV_ARGS(&gravador_)), SEM_DIRECTML);
        const D3D12_COMMAND_QUEUE_DESC q = {D3D12_COMMAND_LIST_TYPE_COMPUTE, 0, D3D12_COMMAND_QUEUE_FLAG_NONE, 0};
        ou_falhar(aparelho_->CreateCommandQueue(&q, IID_PPV_ARGS(&fila_)), SEM_FILA);
        ou_falhar(aparelho_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&cerca_)), SEM_FILA);
        evento_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        const D3D12_DESCRIPTOR_HEAP_DESC d = {D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 8192, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
        ou_falhar(aparelho_->CreateDescriptorHeap(&d, IID_PPV_ARGS(&descritores_)), SEM_MEMORIA);
        passo_do_descritor_ = aparelho_->GetDescriptorHandleIncrementSize(d.Type);
        ou_falhar(aparelho_->CreateRootSignature(0, passo_entrar_na_rede, sizeof passo_entrar_na_rede, IID_PPV_ARGS(&assinatura_)), PASSO_RECUSADO);
        criar_passo(entrar_, passo_entrar_na_rede, sizeof passo_entrar_na_rede);
        criar_passo(abrir_, passo_abrir_saida, sizeof passo_abrir_saida);
        criar_passo(fechar_, passo_fechar_saida, sizeof passo_fechar_saida);
    }

    void criar_passo(Com<ID3D12PipelineState>& p, const BYTE* codigo, size_t n) {
        D3D12_COMPUTE_PIPELINE_STATE_DESC d = {};
        d.pRootSignature = assinatura_.Get();
        d.CS = {codigo, n};
        ou_falhar(aparelho_->CreateComputePipelineState(&d, IID_PPV_ARGS(&p)), PASSO_RECUSADO);
    }

    Com<ID3D12Resource> memoria(UINT64 n, D3D12_HEAP_TYPE tipo = D3D12_HEAP_TYPE_DEFAULT) {
        const bool dela = tipo == D3D12_HEAP_TYPE_DEFAULT;
        D3D12_HEAP_PROPERTIES h = {};
        h.Type = tipo;
        D3D12_RESOURCE_DESC d = {};
        d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width = (std::max<UINT64>(n, 1) + 255) & ~255ull;
        d.Height = d.DepthOrArraySize = d.MipLevels = 1;
        d.SampleDesc.Count = 1;
        d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        d.Flags = dela ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;
        const D3D12_RESOURCE_STATES e = dela ? D3D12_RESOURCE_STATE_COMMON : tipo == D3D12_HEAP_TYPE_UPLOAD ? D3D12_RESOURCE_STATE_GENERIC_READ : D3D12_RESOURCE_STATE_COPY_DEST;
        Com<ID3D12Resource> r;
        ou_falhar(aparelho_->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &d, e, nullptr, IID_PPV_ARGS(&r)), SEM_MEMORIA);
        return r;
    }

    // --- The operations ---

    static DML_BUFFER_TENSOR_DESC tensor(const UINT* tamanhos, const UINT* saltos, UINT64 numeros, bool peso = false) {
        return {DML_TENSOR_DATA_TYPE_FLOAT16, peso ? DML_TENSOR_FLAG_OWNED_BY_DML : DML_TENSOR_FLAG_NONE, 4, tamanhos, saltos, (2 * numeros + 3) & ~3ull, 0};
    }

    Operacao compilar(DML_OPERATOR_TYPE tipo, const void* descricao) const {
        const DML_OPERATOR_DESC d = {tipo, descricao};
        Com<IDMLOperator> o;
        Operacao r;
        ou_falhar(dml_->CreateOperator(&d, IID_PPV_ARGS(&o)), REDE_RECUSADA);
        ou_falhar(dml_->CompileOperator(o.Get(), meia_ ? DML_EXECUTION_FLAG_ALLOW_HALF_PRECISION_COMPUTATION : DML_EXECUTION_FLAG_NONE, IID_PPV_ARGS(&r.o)), REDE_RECUSADA);
        r.pede = r.o->GetBindingProperties();
        return r;
    }

    Operacao convolucao(UINT entram, UINT saem) const {
        const UINT a = (UINT)a_, l = (UINT)l_, te[4] = {1, entram, a, l}, tn[4] = {saem, entram, 3, 3}, tv[4] = {1, saem, 1, 1}, ts[4] = {1, saem, a, l};
        const UINT um[2] = {1, 1}, zero[2] = {0, 0};
        const UINT64 pontos = (UINT64)a * l;
        const DML_BUFFER_TENSOR_DESC e = tensor(te, nullptr, entram * pontos), n = tensor(tn, nullptr, saem * entram * 9ull, true), v = tensor(tv, nullptr, saem, true),
                                     s = tensor(ts, nullptr, saem * pontos);
        const DML_TENSOR_DESC de = {DML_TENSOR_TYPE_BUFFER, &e}, dn = {DML_TENSOR_TYPE_BUFFER, &n}, dv = {DML_TENSOR_TYPE_BUFFER, &v}, ds = {DML_TENSOR_TYPE_BUFFER, &s};
        const DML_CONVOLUTION_OPERATOR_DESC d = {&de, &dn, &dv, &ds, DML_CONVOLUTION_MODE_CROSS_CORRELATION, DML_CONVOLUTION_DIRECTION_FORWARD, 2, um, um, um, um, zero, 1, nullptr};
        return compilar(DML_OPERATOR_CONVOLUTION, &d);
    }

    Operacao ativacao() const {  // max(0, x) + slope * min(0, x), with one slope per channel
        const UINT t[4] = {1, CANAIS, (UINT)a_, (UINT)l_}, saltos[4] = {0, 1, 0, 0};
        const DML_BUFFER_TENSOR_DESC x = tensor(t, nullptr, (UINT64)CANAIS * a_ * l_), i = tensor(t, saltos, CANAIS);
        const DML_TENSOR_DESC dx = {DML_TENSOR_TYPE_BUFFER, &x}, di = {DML_TENSOR_TYPE_BUFFER, &i};
        const DML_ACTIVATION_PARAMETERIZED_RELU_OPERATOR_DESC d = {&dx, &di, &dx};
        return compilar(DML_OPERATOR_ACTIVATION_PARAMETERIZED_RELU, &d);
    }

    // --- The commands ---

    static void transitar(ID3D12GraphicsCommandList* c, ID3D12Resource* r, D3D12_RESOURCE_STATES de, D3D12_RESOURCE_STATES para) {
        D3D12_RESOURCE_BARRIER b = {};
        b.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, de, para};
        c->ResourceBarrier(1, &b);
    }

    static void terminar_de_gravar(ID3D12GraphicsCommandList* c) {
        D3D12_RESOURCE_BARRIER b = {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
        c->ResourceBarrier(1, &b);
    }

    void comecar(Vez& v) {
        ou_falhar(aparelho_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_COMPUTE, IID_PPV_ARGS(&v.memoria)), SEM_MEMORIA);
        ou_falhar(aparelho_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_COMPUTE, v.memoria.Get(), nullptr, IID_PPV_ARGS(&v.comandos)), SEM_MEMORIA);
        ID3D12DescriptorHeap* h[] = {descritores_.Get()};
        v.comandos->SetDescriptorHeaps(1, h);
    }

    Com<IDMLBindingTable> mesa(IDMLDispatchable* o, UINT n) {
        const UINT64 de = (UINT64)descritores_usados_ * passo_do_descritor_;
        const DML_BINDING_TABLE_DESC d = {o, {descritores_->GetCPUDescriptorHandleForHeapStart().ptr + (SIZE_T)de}, {descritores_->GetGPUDescriptorHandleForHeapStart().ptr + de}, n};
        descritores_usados_ += n;
        if (descritores_usados_ > 8192) throw std::runtime_error(tr("the AI asked for more descriptors than there were"));
        Com<IDMLBindingTable> m;
        ou_falhar(dml_->CreateBindingTable(&d, IID_PPV_ARGS(&m)), REDE_DESLIGADA);
        mesas_.push_back(m);
        return m;
    }

    void carregar(const std::wstring& caminho, bool meia) {
        const std::vector<uint8_t> pesos = ler_pesos(caminho);
        meia_ = meia;
        mesas_.clear();
        nucleos_.clear();
        inclinacoes_.clear();
        descritores_usados_ = 0;
        primeira_ = convolucao(3, CANAIS);
        do_meio_ = convolucao(CANAIS, CANAIS);
        ultima_ = convolucao(CANAIS, PLANOS);
        prelu_ = ativacao();
        Vez v;  // only for these commands
        comecar(v);
        std::vector<Com<ID3D12Resource>> segura;  // until the card finishes
        const uint8_t* p = pesos.data();
        const auto subir = [&](UINT64 n) {
            const Com<ID3D12Resource> sobe = memoria(n, D3D12_HEAP_TYPE_UPLOAD), fica = memoria(n);
            void* para = nullptr;
            ou_falhar(sobe->Map(0, nullptr, &para), SEM_MEMORIA);
            memcpy(para, p, (size_t)n);
            sobe->Unmap(0, nullptr);
            p += n;
            v.comandos->CopyBufferRegion(fica.Get(), 0, sobe.Get(), 0, n);
            transitar(v.comandos.Get(), fica.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            segura.push_back(sobe);
            return fica;
        };
        for (int i = 0; i < CAMADAS; i++) {
            const UINT entram = i ? CANAIS : 3, saem = i < CAMADAS - 1 ? CANAIS : PLANOS;
            const UINT64 bn = 18ull * entram * saem, bv = 2ull * saem;
            const Com<ID3D12Resource> nucleo = subir(bn), vies = subir(bv);
            if (i < CAMADAS - 1) inclinacoes_.push_back(subir(2 * CANAIS));
            const Operacao& o = operacao(i);
            Com<IDMLOperatorInitializer> prepara;
            IDMLCompiledOperator* so_ela[] = {o.o.Get()};
            ou_falhar(dml_->CreateOperatorInitializer(1, so_ela, IID_PPV_ARGS(&prepara)), PESOS_RECUSADOS);
            const DML_BINDING_PROPERTIES pede = prepara->GetBindingProperties();
            const auto m = mesa(prepara.Get(), std::max<UINT>(1, pede.RequiredDescriptorCount));
            const Pedaco entradas[3] = {{nullptr, 0, 0}, {nucleo.Get(), 0, (bn + 3) & ~3ull}, {vies.Get(), 0, (bv + 3) & ~3ull}};
            const DML_BUFFER_ARRAY_BINDING todas = {3, entradas};
            const DML_BINDING_DESC de = {DML_BINDING_TYPE_BUFFER_ARRAY, &todas};
            m->BindInputs(1, &de);
            nucleos_.push_back(memoria(o.pede.PersistentResourceSize));
            const Pedaco fica = {nucleos_.back().Get(), 0, o.pede.PersistentResourceSize};
            const DML_BINDING_DESC df = {DML_BINDING_TYPE_BUFFER, &fica};
            if (fica.SizeInBytes) m->BindOutputs(1, &df);
            if (pede.TemporaryResourceSize) {
                const Com<ID3D12Resource> r = memoria(pede.TemporaryResourceSize);
                const Pedaco t = {r.Get(), 0, pede.TemporaryResourceSize};
                const DML_BINDING_DESC dt = {DML_BINDING_TYPE_BUFFER, &t};
                m->BindTemporaryResource(&dt);
                segura.push_back(r);
            }
            gravador_->RecordDispatch(v.comandos.Get(), prepara.Get(), m.Get());
            terminar_de_gravar(v.comandos.Get());
            segura.insert(segura.end(), {nucleo, vies});
        }
        ou_falhar(v.comandos->Close(), PESOS_RECUSADOS);
        ID3D12CommandList* l[] = {v.comandos.Get()};
        fila_->ExecuteCommandLists(1, l);
        Com<ID3D12Fence> pronta;
        ou_falhar(aparelho_->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&pronta)), SEM_FILA);
        ou_falhar(fila_->Signal(pronta.Get(), 1), PESOS_RECUSADOS);
        pronta->SetEventOnCompletion(1, evento_);
        WaitForSingleObject(evento_, INFINITE);
        ou_falhar(aparelho_->GetDeviceRemovedReason(), PESOS_RECUSADOS);
    }

    static std::vector<uint8_t> ler_pesos(const std::wstring& caminho) {
        constexpr size_t PESOS = 2 * ((3 * 64 * 9 + 128) + 32 * (64 * 64 * 9 + 128) + (64 * 12 * 9 + 12));
        std::vector<uint8_t> b(PESOS);
        const HANDLE h = CreateFileW(caminho.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER t = {};
        DWORD n = 0;
        const bool ok = h != INVALID_HANDLE_VALUE && GetFileSizeEx(h, &t) && (size_t)t.QuadPart == PESOS && ReadFile(h, b.data(), (DWORD)PESOS, &n, nullptr) && n == PESOS;
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (!ok) throw std::runtime_error(formatar(tr("%s is missing or damaged: reinstall Goggles Utils"), utf8(caminho).c_str()));
        return b;
    }

    const Operacao& operacao(int camada) const { return !camada ? primeira_ : camada < CAMADAS - 1 ? do_meio_ : ultima_; }

    void ligar(ID3D12GraphicsCommandList* c, const Operacao& o, IDMLBindingTable* m) {
        gravador_->RecordDispatch(c, o.o.Get(), m);
        terminar_de_gravar(c);
    }

    void passar(ID3D12GraphicsCommandList* c, const Com<ID3D12PipelineState>& p, ID3D12Resource* u0, ID3D12Resource* u1, ID3D12Resource* u2, UINT gl, UINT ga) {
        const struct {
            UINT l, a;
            float devolve;
        } medidas = {(UINT)l_, (UINT)a_, 0.5f};
        c->SetComputeRootSignature(assinatura_.Get());
        c->SetPipelineState(p.Get());
        c->SetComputeRoot32BitConstants(0, 3, &medidas, 0);
        c->SetComputeRootUnorderedAccessView(1, u0->GetGPUVirtualAddress());
        c->SetComputeRootUnorderedAccessView(2, u1->GetGPUVirtualAddress());
        c->SetComputeRootUnorderedAccessView(3, u2->GetGPUVirtualAddress());
        c->Dispatch((gl + 7) / 8, (ga + 7) / 8, 1);
        terminar_de_gravar(c);
    }

    // The commands of a frame are always the same: they are recorded once, for each of the frames in flight.
    void gravar_comandos() {
        const UINT64 pontos = (UINT64)l_ * a_, cheio = 2 * CANAIS * pontos;
        quadro_ = memoria(pontos * 3 / 2);
        rgb_ = memoria(6 * pontos);
        x_ = memoria(cheio);
        y_ = memoria(cheio);
        largo_ = memoria(4 * 7 * pontos);
        pronto_ = memoria(6 * pontos);
        UINT64 rascunho = 0;
        for (const Operacao* o : {&primeira_, &do_meio_, &ultima_, &prelu_}) rascunho = std::max(rascunho, o->pede.TemporaryResourceSize);
        rascunho_ = memoria(rascunho);

        std::vector<std::pair<const Operacao*, IDMLBindingTable*>> rede;
        const auto por = [&](const Operacao& o, std::vector<Pedaco> entradas, Pedaco sai, ID3D12Resource* nucleo) {
            const auto m = mesa(o.o.Get(), o.pede.RequiredDescriptorCount);
            std::vector<DML_BINDING_DESC> de;
            for (const Pedaco& e : entradas) de.push_back({e.Buffer ? DML_BINDING_TYPE_BUFFER : DML_BINDING_TYPE_NONE, e.Buffer ? &e : nullptr});
            m->BindInputs((UINT)de.size(), de.data());
            const Pedaco pn = {nucleo, 0, o.pede.PersistentResourceSize}, pr = {rascunho_.Get(), 0, o.pede.TemporaryResourceSize};
            const DML_BINDING_DESC ds = {DML_BINDING_TYPE_BUFFER, &sai}, dn = {DML_BINDING_TYPE_BUFFER, &pn}, dr = {DML_BINDING_TYPE_BUFFER, &pr};
            m->BindOutputs(1, &ds);
            if (pn.SizeInBytes) m->BindPersistentResource(&dn);
            if (pr.SizeInBytes) m->BindTemporaryResource(&dr);
            rede.push_back({&o, m.Get()});
        };
        for (int i = 0; i < CAMADAS; i++) {
            const bool fim = i == CAMADAS - 1;
            por(operacao(i), {i ? Pedaco{x_.Get(), 0, cheio} : Pedaco{rgb_.Get(), 0, 6 * pontos}, {}, {}}, {y_.Get(), 0, fim ? 2 * PLANOS * pontos : cheio}, nucleos_[i].Get());
            if (!fim) por(prelu_, {{y_.Get(), 0, cheio}, {inclinacoes_[i].Get(), 0, 2 * CANAIS}}, {x_.Get(), 0, cheio}, nullptr);
        }
        ou_falhar(aparelho_->GetDeviceRemovedReason(), REDE_DESLIGADA);

        const D3D12_RANGE nada = {0, 0};
        for (Vez& v : vezes_) {
            v.entra = memoria(pontos * 3 / 2, D3D12_HEAP_TYPE_UPLOAD);
            v.sai = memoria(6 * pontos, D3D12_HEAP_TYPE_READBACK);
            ou_falhar(v.entra->Map(0, &nada, (void**)&v.para_entrar), SEM_MEMORIA);
            ou_falhar(v.sai->Map(0, nullptr, (void**)&v.do_que_saiu), SEM_MEMORIA);
            comecar(v);
            ID3D12GraphicsCommandList* c = v.comandos.Get();
            c->CopyBufferRegion(quadro_.Get(), 0, v.entra.Get(), 0, pontos * 3 / 2);
            transitar(c, quadro_.Get(), D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            passar(c, entrar_, quadro_.Get(), rgb_.Get(), pronto_.Get(), l_ / 2, a_);
            for (const auto& [o, m] : rede) ligar(c, *o, m);
            passar(c, abrir_, rgb_.Get(), largo_.Get(), y_.Get(), l_, a_);
            passar(c, fechar_, rgb_.Get(), largo_.Get(), pronto_.Get(), l_ / 2, 2 * a_);
            transitar(c, pronto_.Get(), D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE);
            c->CopyBufferRegion(v.sai.Get(), 0, pronto_.Get(), 0, 6 * pontos);
            ou_falhar(c->Close(), N_("the AI could not record its commands on the graphics card (0x%08lx)"));
        }
    }

    // A gray ramp has to come out as it went in. If the math goes wrong, it comes out black.
    bool acerta() {
        const size_t n = (size_t)l_ * a_;
        std::vector<uint8_t> rampa(n * 3 / 2, 128), saiu;
        for (size_t i = 0; i < n; i++) rampa[i] = uint8_t(64 + 128 * (i % l_) / l_);
        entrar(rampa);
        acabou_ = true;
        sair(saiu);
        acabou_ = false;
        double longe = 0;
        for (size_t i = 0; i < n; i++) longe += std::abs(saiu[(i / l_) * 4 * l_ + (i % l_) * 2] - rampa[i]);
        return longe / n < 8;
    }
};

}  // namespace dvr
