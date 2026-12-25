// dvr.h: the conversion of the recordings of Visor's analog DVR into full-height video without
// interlacing, 480p at 59.94 frames/s for NTSC and 576p at 50 for PAL. The app and the command line share
// it; reading the file is the job of dvr_recording.h.
//
// The plan says which field goes in each period of the video, and whether it goes as it came, shifted half
// a line, or black. The rules came from Visor-Mods/dvr-decoder, MIT license (plan.ts, fields.ts, frames.ts
// and fit.ts), with their tests, which are in the self-test.
//
// Each field becomes a full frame. For the enhanced image, dvr_gpu.h makes it, on the graphics card, and
// with AI it also goes through the network of dvr_ai.h, which doubles the size. For the original image, as in
// Visor, the fields are joined two by two, and ffmpeg's bwdif deinterlaces them. The encoder is the one on the
// NVIDIA card or, without it, the one in Windows, and not the x264 of the original, which is GPL.

#pragma once

#include "dvr_power.h"
#include "dvr_recording.h"
#include "dvr_ai.h"
#include "dvr_gpu.h"

namespace dvr {

// --- The plan -------------------------------------------------------------------------------

enum class Feito : uint8_t { COMO_VEIO, DESLOCADO, PRETO, INSERIDO };  // an inserted one is a shifted one that fills a cut

struct Periodo {
    uint32_t imagem = 0;
    Linhas linhas = DE_CIMA;  // the ones the period takes up in the frame
    Feito feito = Feito::COMO_VEIO;
};

inline Linhas as_outras(Linhas l) { return l == DE_CIMA ? DE_BAIXO : DE_CIMA; }

struct Plano {
    std::vector<Periodo> periodos;
    size_t sem_marca = 0, segurados = 0, do_aviso = 0;

    Linhas primeiras() const { return periodos.empty() ? DE_CIMA : periodos[0].linhas; }
    size_t contar(Feito f) const {
        return (size_t)std::count_if(periodos.begin(), periodos.end(), [f](const Periodo& p) { return p.feito == f; });
    }
};

class Planejador {
public:
    // The guess is about the lines of the first picture, for a recording without any marks.
    Planejador(const Marcas& marcas, const std::vector<uint32_t>& campos, std::optional<Linhas> palpite)
        : marcas_(marcas), campos_(campos), palpite_(palpite) {}

    Plano planejar() {
        for (uint32_t i = 0; i < marcas_.size(); i++) {
            const auto& m = marcas_[i];
            if (m && m->tipo == Tipo::AVISO) {
                plano_.do_aviso++;
                continue;
            }
            if (!m)
                por_sem_marca(i);
            else if (m->tipo == Tipo::PRETA)
                por(i, Feito::PRETO, NENHUMAS);
            else if (m->tipo == Tipo::REPETIDA)
                por(i, Feito::COMO_VEIO, m->linhas);
            else
                por_campo(i, *m);
            for (uint32_t k = 1; k < campos_[i]; k++) {
                plano_.segurados++;
                por(i, Feito::COMO_VEIO, m ? m->linhas : NENHUMAS);
            }
        }
        return std::move(plano_);
    }

private:
    const Marcas& marcas_;
    const std::vector<uint32_t>& campos_;
    std::optional<Linhas> palpite_, vez_;  // vez_: the lines of the next period
    std::optional<Marca> ultima_;
    Plano plano_;

    void por(uint32_t imagem, Feito feito, Linhas dela) {
        if (!vez_) vez_ = dela == NENHUMAS ? DE_CIMA : dela;
        if (feito == Feito::COMO_VEIO && dela != NENHUMAS && dela != *vez_) feito = Feito::DESLOCADO;
        plano_.periodos.push_back({imagem, *vez_, feito});
        vez_ = as_outras(*vez_);
    }

    void por_sem_marca(uint32_t i) {
        plano_.sem_marca++;
        por(i, Feito::COMO_VEIO, palpite_.value_or(NENHUMAS));  // just one mark that was lost: the picture counts as it comes
        if (palpite_) palpite_ = as_outras(*palpite_);
    }

    void por_campo(uint32_t i, const Marca& m) {
        const bool choca = vez_ && m.linhas != NENHUMAS && m.linhas != *vez_;
        // Without this, a parity change that stays would blur everything after it.
        if (choca && (houve_corte(m) || paridade_firme(i))) por(i, Feito::INSERIDO, NENHUMAS);
        por(i, Feito::COMO_VEIO, m.linhas);
        ultima_ = m;
    }

    bool houve_corte(const Marca& m) const {
        if (!ultima_) return false;
        if ((m.campo | ultima_->campo) & 0x80000000) return true;  // the decoder did not know the number
        return m.epoca != ultima_->epoca || m.campo != ultima_->campo + 1;
    }

    // The new parity is confirmed by four more fields; a held picture would switch it back by itself.
    bool paridade_firme(size_t i) const {
        if (i + 4 >= marcas_.size()) return false;
        Linhas l = marcas_[i]->linhas;
        for (size_t j = i; j <= i + 4; j++, l = as_outras(l))
            if (campos_[j] != 1 || !marcas_[j] || marcas_[j]->tipo != Tipo::CAMPO || marcas_[j]->linhas != l) return false;
        return true;
    }
};

inline Plano planejar(const Marcas& marcas, const std::vector<uint32_t>& campos, std::optional<Linhas> palpite = {}) {
    return Planejador(marcas, campos, palpite).planejar();
}

// What the file says about the pictures, and what comes out of it, in two lines.
inline std::string descrever(const Marcas& marcas, const Plano& p) {
    size_t com = 0, tipos[4] = {}, linhas[3] = {}, saltos = 0;
    std::optional<Marca> ultima;
    for (const auto& m : marcas) {
        if (!m) continue;
        com++;
        tipos[(int)m->tipo]++;
        if (m->tipo != Tipo::CAMPO) continue;
        linhas[m->linhas]++;
        if (ultima && (m->epoca != ultima->epoca || m->campo != ultima->campo + 1)) saltos++;
        ultima = m;
    }
    // i18n: a line of the log. The notice is the text card at the start of a recording; a held period repeats the picture before it
    return formatar(tr("%zu pictures, %zu with a mark: %zu fields (%zu top, %zu bottom, %zu without lines), %zu repeated, %zu black, "
                       "%zu from the notice; %zu jumps in the count; %zu held periods"),
                    marcas.size(), com, tipos[0], linhas[DE_CIMA], linhas[DE_BAIXO], linhas[NENHUMAS], tipos[1], tipos[2], tipos[3], saltos,
                    p.segurados) +
           "\n" +
           formatar(p.primeiras() == DE_CIMA
                        ? tr("output: starts with the top lines, %zu periods as they came, %zu shifted half a line, %zu inserted, %zu black")
                        : tr("output: starts with the bottom lines, %zu periods as they came, %zu shifted half a line, %zu inserted, %zu black"),
                    p.contar(Feito::COMO_VEIO), p.contar(Feito::DESLOCADO), p.contar(Feito::INSERIDO), p.contar(Feito::PRETO));
}

// --- The fields -----------------------------------------------------------------------------

// The pictures in 4:2:0, with the three planes one after the other.
class Campos {
public:
    Campos(int largura, int altura) : l_(largura), a_(altura) {}

    size_t bytes() const { return (size_t)l_ * a_ * 3 / 2; }

    Bytes preto() const {
        Bytes b(bytes(), 128);
        std::fill_n(b.begin(), (size_t)l_ * a_, (uint8_t)16);
        return b;
    }

    // The lines of the field moved by half a line, to the place of the others: each one is the average of two neighbors.
    Bytes deslocar(const Bytes& campo, Linhas para) const {
        Bytes r(campo);
        cada_plano([&](size_t de, size_t largura, size_t linhas) {
            const size_t n = largura * (linhas - 1);
            uint8_t* fora = r.data() + de + (para == DE_BAIXO ? 0 : largura);
            const uint8_t *x = campo.data() + de, *y = x + largura;
            for (size_t i = 0; i < n; i++) fora[i] = uint8_t((x[i] + y[i] + 1) >> 1);
        });
        return r;
    }

    // The full frame, with one field on the even lines and the other on the odd ones.
    Bytes tecer(const Bytes& de_cima, const Bytes& de_baixo) const {
        Bytes r(2 * bytes());
        cada_plano([&](size_t de, size_t largura, size_t linhas) {
            for (size_t k = 0; k < linhas; k++) {
                uint8_t* fora = r.data() + 2 * (de + k * largura);
                memcpy(fora, de_cima.data() + de + k * largura, largura);
                memcpy(fora + largura, de_baixo.data() + de + k * largura, largura);
            }
        });
        return r;
    }

    // Weaves a pair both ways, and says whether it is smoother with the first one on top: this votes on the
    // lines of a recording without marks. Skips the edges, where the analog signal is dirty.
    bool primeiro_em_cima(const Bytes& primeiro, const Bytes& segundo) const {
        uint64_t em_cima = 0, em_baixo = 0;
        for (int r = 8; r < a_ - 8; r += 3) {
            const uint8_t *p = primeiro.data() + (size_t)r * l_, *s = segundo.data() + (size_t)r * l_;
            for (int x = l_ / 8; x < l_ - l_ / 8; x += 9) {
                em_cima += std::abs(p[x] - s[x]) + std::abs(s[x] - p[x + l_]);
                em_baixo += std::abs(s[x] - p[x]) + std::abs(p[x] - s[x + l_]);
            }
        }
        return em_cima < em_baixo;
    }

private:
    int l_, a_;

    template <class F>
    void cada_plano(F f) const {
        const size_t y = (size_t)l_ * a_, c = y / 4;
        f((size_t)0, (size_t)l_, (size_t)a_);
        f(y, (size_t)l_ / 2, (size_t)a_ / 2);
        f(y + c, (size_t)l_ / 2, (size_t)a_ / 2);
    }
};

// --- The requested size ---------------------------------------------------------------------

inline constexpr int MENOR_TAXA = 20;  // kb/s

// The bitrate, in kb/s, at which the video fits in that many bytes, with the MP4 index and 6% to spare; 0: it does not fit.
inline int taxa_que_cabe(uint64_t bytes, uint64_t quadros, double segundos) {
    const double video = (double)bytes - 4096 - 16.0 * quadros;
    const double kbps = segundos > 0 ? std::floor(video * 8 * 0.94 / segundos / 1000) : 0;
    return kbps < MENOR_TAXA ? 0 : (int)std::min(kbps, 1e6);
}

// The bitrate to try after one that went over the size.
inline int taxa_menor(int kbps, uint64_t saiu, uint64_t maximo) {
    return std::max(1, std::min(kbps - 1, (int)std::floor((double)kbps * maximo / saiu * 0.93)));
}

// --- The encoding ---------------------------------------------------------------------------

enum class Codificador { NVIDIA, WINDOWS };

// NVENC, if the card and the driver have it: only by encoding can one tell. Takes a fraction of a second, the first time.
inline Codificador codificador_deste_pc() {
    static const bool nvenc = [] {
        Ffmpeg f;
        std::string erro;
        if (!f.abrir({L"-loglevel", L"quiet", L"-f", L"rawvideo", L"-pix_fmt", L"yuv420p", L"-video_size", L"640x480", L"-i", L"pipe:0",
                      L"-c:v", L"h264_nvenc", L"-f", L"rawvideo", L"pipe:1"},
                     false, erro))
            return false;
        f.entregar(Bytes(640 * 480 * 3 / 2, 128));
        f.encerrar_entrada();
        return f.esperar(10000) == 0;
    }();
    return nvenc ? Codificador::NVIDIA : Codificador::WINDOWS;
}

struct Qualidade {
    const wchar_t* nome;
    int cq, do_windows;  // the value for each encoder, measured on a flight by PSNR against CRF 16, 20, 24 and 28 of the original; 0: lossless
};
inline constexpr Qualidade QUALIDADES[] = {
    // i18n: the choices of the DVR quality, from the biggest file to the smallest
    {N_(L"Lossless"), 0, 0}, {N_(L"High"), 17, 71}, {N_(L"Balanced"), 21, 56}, {N_(L"Medium"), 26, 43}, {N_(L"Smallest"), 31, 29}};
inline constexpr int SEM_PERDAS = 0, ALTA = 1;

enum class Imagem { MELHORADA, COM_IA, ORIGINAL };
// i18n: the choices of the DVR image
inline constexpr const wchar_t* IMAGENS[] = {N_(L"Enhanced"), N_(L"Enhanced with AI"), N_(L"Visor original")};

struct Ajustes {
    Imagem imagem = Imagem::MELHORADA;
    int qualidade = ALTA;  // an index into QUALIDADES
    int kbps = 0;          // 0: whatever the quality asks for
    uint64_t maximo = 0;   // in bytes; 0: no limit
    int watts = WATTS_DE_FABRICA;  // the most the graphics card can draw; 0: no limit, on the processor either
    Codificador codificador = Codificador::NVIDIA;
};

using Argumentos = std::vector<std::wstring>;

// When enlarged, the image loses the same, as measured, with a CQ some 4 higher.
inline Argumentos argumentos_do_codificador(Codificador c, int qualidade, int kbps, bool ampliada = false) {
    const Qualidade& q = QUALIDADES[qualidade];
    const std::wstring taxa = std::to_wstring(kbps) + L"k", pico = std::to_wstring(2 * kbps) + L"k";
    if (c == Codificador::WINDOWS) {
        if (kbps) return {L"-c:v", L"h264_mf", L"-b:v", taxa};
        if (!q.cq) throw Erro(tr("lossless conversion needs an NVIDIA card"));
        return {L"-c:v", L"h264_mf", L"-rate_control", L"quality", L"-quality", std::to_wstring(q.do_windows)};
    }
    Argumentos a = {L"-c:v", L"h264_nvenc", L"-preset", L"p7", L"-tune", kbps || q.cq ? L"hq" : L"lossless"};
    if (kbps || q.cq) a.insert(a.end(), {L"-profile:v", L"high"});  // the default is Main, which compresses less
    if (kbps)
        for (const std::wstring& x : Argumentos{L"-rc", L"vbr", L"-multipass", L"fullres", L"-b:v", taxa, L"-maxrate", pico, L"-bufsize", pico}) a.push_back(x);
    else if (q.cq)  // with -maxrate, because without it NVENC cuts the bitrate well before the requested quality
        for (const std::wstring& x : Argumentos{L"-rc", L"vbr", L"-cq", std::to_wstring(q.cq + (ampliada ? 4 : 0)), L"-b:v", L"0", L"-maxrate", L"50M", L"-bufsize", L"50M"})
            a.push_back(x);
    return a;
}

// VISR_0007_UNPROCESSED.mp4 becomes VISR_0007.mp4; any other name gets _PROCESSED, as in the original.
inline std::wstring nome_da_saida(const std::wstring& entrada) {
    std::wstring n = entrada.substr(entrada.find_last_of(L"\\/") + 1);
    if (const size_t ponto = n.rfind(L'.'); ponto != std::wstring::npos && ponto) n.resize(ponto);
    const std::wstring fim = L"unprocessed";
    if (n.size() > fim.size() && minusculas(n).compare(n.size() - fim.size(), fim.size(), fim) == 0) {
        std::wstring antes = n.substr(0, n.size() - fim.size());
        if (std::wstring(L" _-").find(antes.back()) != std::wstring::npos) antes.pop_back();
        if (!antes.empty()) return antes + L".mp4";
    }
    return n + L"_PROCESSED.mp4";
}

// --- The conversion -------------------------------------------------------------------------

enum class Fase { LENDO, CONVERTENDO, AJUSTANDO };  // AJUSTANDO: again, at a lower bitrate, to fit the size

struct Convertido {
    std::string erro;   // empty: the file is complete
    std::string aviso;  // why the image is not the requested one
    bool parou = false;
    uint64_t bytes = 0;
    double segundos = 0;  // of video
    int kbps = 0;         // the bitrate it came down to in order to fit; 0: there was no need
    bool sem_marcas = false;  // the order of the fields was a guess
};

// One recording at a time, on the thread of the caller. Until it is complete, the file is named .partial.
class Conversao {
public:
    Ajustes o;
    std::atomic<bool> parar{false};
    std::function<void(const std::string&)> avisar = [](const std::string&) {};
    std::function<void(Fase, double)> andar = [](Fase, double) {};  // from 0 to 1

    Convertido converter(const std::wstring& entrada, const std::wstring& saida) {
        Convertido r;
        const std::wstring parcial = saida + L".partial";
        try {
            const std::wstring pasta = saida.substr(0, saida.find_last_of(L"\\/") + 1);
            if (!pasta.empty() && GetFileAttributesW(pasta.c_str()) == INVALID_FILE_ATTRIBUTES) throw Erro(formatar(tr("the output folder does not exist: %s"), utf8(pasta).c_str()));
            if (GetFileAttributesW(saida.c_str()) != INVALID_FILE_ATTRIBUTES) throw Erro(formatar(tr("the file %s already exists"), utf8(saida).c_str()));
            const Gravacao g = abrir_gravacao(entrada, [this](double f) { passo(Fase::LENDO, f); });
            const Plano p = planejar_gravacao(entrada, g);
            r.sem_marcas = !g.tem_marcas();
            if (p.periodos.empty()) throw Erro(tr("the recording has only the notice at the start, and no pictures of the flight"));
            r.segundos = (double)p.periodos.size() * g.duracoes.passo / g.escala;
            imagem_ = o.imagem;
            aviso_.clear();
            r.kbps = codificar_no_tamanho({entrada, parcial, g, p}, r.segundos);
            r.aviso = aviso_;
            r.bytes = tamanho(parcial);
            if (g.feita_em) datar(parcial, g.feita_em);
            if (!MoveFileExW(parcial.c_str(), saida.c_str(), 0)) throw Erro(formatar(tr("could not give the file its name (Windows error %lu)"), GetLastError()));
            return r;
        } catch (const Parada&) {
            r.parou = true;
        } catch (const std::exception& e) {
            r.erro = e.what();
        }
        DeleteFileW(parcial.c_str());
        return r;
    }

    // What the file says, without converting it.
    std::string examinar(const std::wstring& entrada) {
        const Gravacao g = abrir_gravacao(entrada, [this](double f) { passo(Fase::LENDO, f); });
        return descrever(g.marcas, planejar(g.marcas, g.duracoes.campos, palpite(entrada, g)));
    }

private:
    struct Parada {};
    struct Trabalho {
        const std::wstring &entrada, &saida;
        const Gravacao& gravacao;
        const Plano& plano;
    };

    Imagem imagem_ = Imagem::MELHORADA;  // the one that comes out: the requested one, or the one the card allows
    std::string aviso_;

    void passo(Fase f, double feito) const {
        if (parar) throw Parada{};
        andar(f, feito);
    }

    static uint64_t tamanho(const std::wstring& caminho) {  // from the open file, because the size in the folder lags while the file is being written
        const HANDLE h = CreateFileW(caminho.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                     OPEN_EXISTING, 0, nullptr);
        LARGE_INTEGER t = {};
        if (h == INVALID_HANDLE_VALUE) return 0;
        GetFileSizeEx(h, &t);
        CloseHandle(h);
        return (uint64_t)t.QuadPart;
    }

    static void datar(const std::wstring& caminho, int64_t segundos) {
        const uint64_t t = (uint64_t)(segundos + 11644473600) * 10000000;
        const FILETIME f = {(DWORD)t, (DWORD)(t >> 32)};
        const HANDLE h = CreateFileW(caminho.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return;
        SetFileTime(h, nullptr, nullptr, &f);
        CloseHandle(h);
    }

    Plano planejar_gravacao(const std::wstring& entrada, const Gravacao& g) {
        const Plano p = planejar(g.marcas, g.duracoes.campos, palpite(entrada, g));
        avisar(descrever(g.marcas, p));
        return p;
    }

    double do_processador() const { return o.watts ? PROCESSADOR_NO_LIMITE : 1; }

    void abrir_decodificador(Ffmpeg& f, const std::wstring& entrada, const Argumentos& ate = {}) {
        f.ao_reclamar = [this](const std::string& l) { avisar(formatar(tr("decoder: %s"), l.c_str())); };
        f.processador = do_processador();
        Argumentos a = {L"-nostdin", L"-hide_banner", L"-loglevel", L"error", L"-i", entrada, L"-map", L"0:v:0", L"-fps_mode", L"passthrough", L"-enc_time_base", L"demux"};
        a.insert(a.end(), ate.begin(), ate.end());
        a.insert(a.end(), {L"-f", L"rawvideo", L"-pix_fmt", L"yuv420p", L"pipe:1"});
        std::string erro;
        if (!f.abrir(a, true, erro)) throw Erro(erro);
    }

    // Which lines the first picture of a recording without any marks has, from the first 160 pairs.
    std::optional<Linhas> palpite(const std::wstring& entrada, const Gravacao& g) {
        if (g.tem_marcas()) return {};
        const Campos c(g.largura, g.altura);
        Ffmpeg decodificador;
        abrir_decodificador(decodificador, entrada, {L"-frames:v", L"161"});
        Bytes antes(c.bytes()), esta(c.bytes());
        int votos = 0, pares = 0;
        for (bool ha = decodificador.ler(antes.data(), antes.size()); ha && decodificador.ler(esta.data(), esta.size()); std::swap(antes, esta), pares++) {
            passo(Fase::LENDO, 1);
            votos += c.primeiro_em_cima(antes, esta) == (pares % 2 == 0) ? 1 : -1;
        }
        const Linhas l = votos >= 0 ? DE_CIMA : DE_BAIXO;
        avisar(formatar(l == DE_CIMA ? tr("the recording has no marks: the fields are taken alternately, starting with the top lines (by a margin of %d in %d pairs); "
                                          "if a picture was repeated or lost, the order may be swapped from there on")
                                     : tr("the recording has no marks: the fields are taken alternately, starting with the bottom lines (by a margin of %d in %d pairs); "
                                          "if a picture was repeated or lost, the order may be swapped from there on"),
                        std::abs(votos), pares));
        return l;
    }

    // Returns the bitrate it came down to, if it had to be lowered to fit.
    int codificar_no_tamanho(const Trabalho& t, double segundos) {
        if (!o.maximo) {
            codificar(t, o.kbps, Fase::CONVERTENDO);
            return 0;
        }
        const int cabe = taxa_que_cabe(o.maximo, t.plano.periodos.size() + 1, segundos);
        if (!cabe) throw Erro(formatar(tr("%.0f s of video do not fit in %g MB"), segundos, o.maximo / 1e6));
        // First as requested: a short recording usually fits, and then loses nothing.
        if ((!o.kbps || o.kbps <= cabe) && codificar(t, o.kbps, Fase::CONVERTENDO) && tamanho(t.saida) <= o.maximo) return 0;
        int kbps = o.kbps ? std::min(o.kbps, cabe) : cabe;
        for (int vez = 0; vez < 4 && kbps >= MENOR_TAXA; vez++) {
            avisar(formatar(tr("at %d kb/s, to fit in %g MB"), kbps, o.maximo / 1e6));
            codificar(t, kbps, Fase::AJUSTANDO);
            const uint64_t saiu = tamanho(t.saida);
            if (saiu <= o.maximo) return kbps;
            kbps = taxa_menor(kbps, saiu, o.maximo);
        }
        throw Erro(formatar(tr("the video did not get below %g MB"), o.maximo / 1e6));
    }

    // Creates what the requested image uses on the card. If that fails, the closest one that works is used.
    void abrir_a_placa(const Gravacao& g, std::unique_ptr<Melhorador>& melhora, std::unique_ptr<Ampliador>& amplia) {
        const auto trocar = [this](const std::exception& porque, Imagem fica) {
            imagem_ = fica;
            // i18n: the reason, and the name of the DVR image used instead: "Enhanced" or "Visor original"
            aviso_ = formatar(tr("%s; using %s instead"), porque.what(), utf8(tr(IMAGENS[(int)fica])).c_str());
            avisar(aviso_);
        };
        if (imagem_ == Imagem::COM_IA) {
            try {
                amplia = std::make_unique<Ampliador>(g.largura, 2 * g.altura, pasta_do_executavel() + L"\\ai\\realesr-general-x4v3.bin");
            } catch (const std::runtime_error& e) {
                trocar(e, Imagem::MELHORADA);
            }
        }
        if (imagem_ == Imagem::ORIGINAL) return;
        try {
            melhora = std::make_unique<Melhorador>(g.largura, g.altura);
            if (amplia) melhora->ate = Melhorador::LIMPEZA;  // the sharpness and the contrast come after the network
        } catch (const std::runtime_error& e) {
            amplia.reset();
            trocar(e, Imagem::ORIGINAL);
        }
    }

    Argumentos argumentos_do_quadro(const Trabalho& t, const Argumentos& video) const {
        const Gravacao& g = t.gravacao;
        const bool tecidos = imagem_ == Imagem::ORIGINAL;  // two fields in each input frame
        const int vezes = imagem_ == Imagem::COM_IA ? 2 : 1;
        const std::wstring ordem = t.plano.primeiras() == DE_CIMA ? L"tff" : L"bff";
        // The colors go on both the input and the output, so that no ffmpeg converts the pixels between the two.
        Argumentos cores = {L"-color_range", g.cores.faixa_inteira ? L"2" : L"1"};
        for (const auto& [nome, v] : {std::pair{L"-colorspace", g.cores.matriz}, {L"-color_primaries", g.cores.primarias}, {L"-color_trc", g.cores.transferencia}})
            if (v) cores.insert(cores.end(), {nome, std::to_wstring(v)});
        Argumentos a = {L"-hide_banner", L"-loglevel", L"error", L"-y", L"-f", L"rawvideo", L"-pix_fmt", L"yuv420p", L"-video_size",
                        std::to_wstring(vezes * g.largura) + L"x" + std::to_wstring(vezes * 2 * g.altura), L"-framerate",
                        std::to_wstring(g.escala) + L"/" + std::to_wstring((tecidos ? 2ull : 1ull) * g.duracoes.passo)};
        a.insert(a.end(), cores.begin(), cores.end());
        a.insert(a.end(), {L"-i", L"pipe:0", L"-vf",
                           (tecidos ? L"setfield=" + ordem + L",bwdif=mode=send_field:parity=" + ordem + L":deint=all," : std::wstring()) + L"setsar=" +
                               std::to_wstring(2ull * g.pixel.largura) + L"/" + std::to_wstring(g.pixel.altura)});
        a.insert(a.end(), video.begin(), video.end());
        a.insert(a.end(), {L"-pix_fmt", L"yuv420p"});
        a.insert(a.end(), cores.begin(), cores.end());
        if (g.feita_em) {
            const time_t quando = (time_t)g.feita_em;
            tm d = {};
            gmtime_s(&d, &quando);
            a.insert(a.end(), {L"-metadata", larga(formatar("creation_time=%04d-%02d-%02dT%02d:%02d:%02dZ", d.tm_year + 1900, d.tm_mon + 1,
                                                            d.tm_mday, d.tm_hour, d.tm_min, d.tm_sec))});
        }
        a.insert(a.end(), {L"-movflags", L"+faststart", L"-f", L"mp4", t.saida});
        return a;
    }

    // What is ready goes to the encoder; false if it is no longer writing.
    template <class De>
    static bool escoar(De& de, Ffmpeg& codificador) {
        for (Bytes q; de.sair(q);)
            if (!codificador.entregar(std::move(q))) return false;
        return true;
    }

    bool escoar(Melhorador& melhora, Ampliador& amplia, Ffmpeg& codificador) const {
        for (Bytes q; melhora.sair(q);) {
            if (parar) throw Parada{};
            amplia.entrar(q);
            if (!escoar(amplia, codificador)) return false;
        }
        return true;
    }

    // One whole pass. False if, going by the quality, the file has already gone over the requested size.
    bool codificar(const Trabalho& t, int kbps, Fase fase) {
        std::mutex m;
        std::string reclamacao;
        std::unique_ptr<Melhorador> melhora;
        std::unique_ptr<Ampliador> amplia;
        abrir_a_placa(t.gravacao, melhora, amplia);
        Ffmpeg decodificador, codificador;  // after what they use: they die first
        codificador.ao_reclamar = [&](const std::string& l) {
            std::lock_guard<std::mutex> g(m);
            if (reclamacao.empty()) reclamacao = l;
        };
        codificador.processador = do_processador();
        std::string erro;
        if (!codificador.abrir(argumentos_do_quadro(t, argumentos_do_codificador(o.codificador, o.qualidade, kbps, imagem_ == Imagem::COM_IA)), false, erro)) throw Erro(erro);
        abrir_decodificador(decodificador, t.entrada);

        const Campos c(t.gravacao.largura, t.gravacao.altura);
        const auto& periodos = t.plano.periodos;
        Bytes imagem(c.bytes());
        size_t lidas = 0;
        auto campo = [&](const Periodo& p) {
            for (; lidas <= p.imagem; lidas++)
                if (!decodificador.ler(imagem.data(), imagem.size()))
                    throw Erro(formatar(tr("the decoder gave %zu pictures, and the file has %zu"), lidas, t.gravacao.imagens()));
            if (p.feito == Feito::PRETO) return c.preto();
            return p.feito == Feito::COMO_VEIO ? imagem : c.deslocar(imagem, p.linhas);
        };
        Freio freio(melhora ? o.watts : 0);  // the original barely uses the card
        bool aceita = true;
        const auto passou = [&](size_t i) { return o.maximo && !kbps && i % 120 == 0 && tamanho(t.saida) > o.maximo; };
        const auto tirar = [&] { return amplia ? escoar(*melhora, *amplia, codificador) : escoar(*melhora, codificador); };
        for (size_t i = 0; melhora && i < periodos.size() && aceita; i++) {
            passo(fase, (double)i / periodos.size());
            freio.segurar();
            melhora->entrar(campo(periodos[i]).data(), periodos[i].linhas == DE_BAIXO, periodos[i].feito != Feito::COMO_VEIO);
            aceita = tirar();
            if (passou(i)) return false;
        }
        if (melhora && aceita) {
            melhora->acabar();
            aceita = tirar();
        }
        if (amplia && aceita) {
            amplia->acabar();
            aceita = escoar(*amplia, codificador);
        }
        for (size_t i = 0; !melhora && i < periodos.size() && aceita; i += 2) {
            passo(fase, (double)i / periodos.size());
            const Bytes a = campo(periodos[i]);
            // A field left over at the end is paired with itself, shifted.
            const Bytes b = i + 1 < periodos.size() ? campo(periodos[i + 1]) : c.deslocar(a, as_outras(periodos[i].linhas));
            aceita = codificador.entregar(periodos[i].linhas == DE_CIMA ? c.tecer(a, b) : c.tecer(b, a));
            if (passou(i)) return false;
        }
        codificador.encerrar_entrada();
        while (!codificador.saiu(100)) passo(fase, 1);  // at the end, ffmpeg rewrites the file with the index at the front
        if (codificador.esperar(0) || !aceita) {
            std::lock_guard<std::mutex> g(m);
            throw Erro(reclamacao.empty() ? tr("the video could not be written") : formatar(tr("the video could not be written: %s"), reclamacao.c_str()));
        }
        return true;
    }
};

}  // namespace dvr
