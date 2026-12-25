// liveview.h: the LiveView engine, which receives the goggles screen, decodes it and records it. It is shared by
// the app and the command line.
//
// The video is the same H.264, and comes by one of two ways: from Tinkerglass Screen Cast, over a USB channel, which is
// in screencast.h, or from DJI, over the USB network, which is in this file. In the latter, the goggles send it in UDP
// pieces, from 192.168.60.2:9003, to whoever greets them from port 12346 of 192.168.60.1. The protocol, the choice of where
// a recording starts and the ffmpeg arguments came from the C# app of Goggle 3 LiveView (LiveProtocol.cs,
// UdpVideoReceiver.cs, H264RecordingStart.cs and FfmpegVideoSession.cs), with their tests, which are in the self-test.
// What is new, from the Android LiveSession.kt, is asking for the video again when it stops, instead of ending.
//
// The decoding is done by ffmpeg/ffmpeg.exe, next to the executable, a separate process; another one records, without
// recompressing: the MP4 has the video as the goggles sent it. Each one receives through its own queue, so
// that a slow decoder does not make the recording lose anything.

#pragma once

#include "ffmpeg_process.h"
#include "usb_network.h"
#include "screencast.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace liveview {

using Bytes = std::vector<uint8_t>;

inline constexpr int LARGURA_IMAGEM = 1920, ALTURA_IMAGEM = 1080;  // the decoder's, whatever the goggles' is
inline constexpr size_t BYTES_IMAGEM = size_t(LARGURA_IMAGEM) * ALTURA_IMAGEM * 4;
inline constexpr int PORTA_LIVEVIEW = 9003, PORTA_LOCAL = 12346;

// --- DJI protocol ----------------------------------------------------------------------------------

inline uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
inline void por_le16(uint8_t* p, uint16_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
}

inline uint8_t xor_cabecalho(const uint8_t* p) {
    uint8_t r = 0;
    for (int i = 0; i < 7; i++) r ^= p[i];
    return r;
}

struct Recebido {
    std::optional<Bytes> video;   // a complete unit
    std::optional<Bytes> recibo;  // what is sent back to the goggles
    bool confirmada = false;      // the goggles accepted the session
};

// A session with the goggles. Used by a single thread.
class Protocolo {
public:
    explicit Protocolo(uint16_t sessao = uint16_t(std::random_device{}())) : sessao_(sessao) {}

    uint64_t bytes_de_video = 0;
    uint64_t incompletas = 0;  // units dropped with pieces missing: video that was lost on the way

    Bytes cumprimento() const {
        Bytes b = {0x30, 0x80, 0, 0, 0, 0, 0, 0, 0xd0, 0xe9, 0x64, 0, 0x64, 0, 0xc0, 0x05,
                   0x14, 0, 0, 0x0a, 0, 0x64, 0, 0x64, 0, 0xc0, 0x05, 0x14, 0, 0, 0x64, 0,
                   0x14, 0, 0x64, 0, 0xc0, 0x05, 0x14, 0, 0, 0x64, 0, 1, 1, 4, 0x0a, 2};
        por_le16(&b[2], sessao_);
        b[7] = xor_cabecalho(b.data());
        return b;
    }

    Recebido receber(const uint8_t* m, size_t n) {
        Recebido r;
        if (n < 8 || size_t(le16(m) & 0x7fff) != n || le16(m + 2) != sessao_ || m[7] != xor_cabecalho(m)) return r;
        if (m[6] == 0) {
            r.confirmada = true;
            return r;
        }
        if (m[6] != 2 || n < CABECALHO) return r;
        const int total = m[17] & 0x7f;
        const int parte = (m[17] >> 7) | (m[18] << 1) | (m[19] << 9);
        if (total == 0 || parte >= total) return r;
        const uint16_t sequencia = le16(m + 4);
        const uint16_t chave = uint16_t((sequencia & 0xfff8) - parte * 8);
        auto it = unidades_.find(chave);
        if (it == unidades_.end()) {
            if (unidades_.size() >= MAX_UNIDADES) {
                const auto velha = unidades_.find(ordem_.front());
                if (!velha->second.completa) incompletas++;
                unidades_.erase(velha);
                ordem_.pop_front();
            }
            it = unidades_.emplace(chave, Unidade{}).first;
            it->second.partes.resize(size_t(total));
            ordem_.push_back(chave);
        }
        Unidade& u = it->second;
        if (u.partes.size() != size_t(total)) return r;
        if (parte + 1 == total) r.recibo = recibo(sequencia);
        if (u.completa || u.partes[parte]) return r;
        u.partes[parte] = Bytes(m + CABECALHO, m + n);
        bytes_de_video += n - CABECALHO;
        if (++u.recebidas != total) return r;
        Bytes v;
        size_t tamanho = 0;
        for (const auto& p : u.partes) tamanho += p->size();
        v.reserve(tamanho);
        for (const auto& p : u.partes) v.insert(v.end(), p->begin(), p->end());
        for (auto& p : u.partes) p = Bytes();  // the mark against repeats stays, without the content
        u.completa = true;
        r.video = std::move(v);
        return r;
    }

private:
    static constexpr size_t CABECALHO = 20, MAX_UNIDADES = 32;
    struct Unidade {
        std::vector<std::optional<Bytes>> partes;
        int recebidas = 0;
        bool completa = false;
    };
    uint16_t sessao_;
    std::unordered_map<uint16_t, Unidade> unidades_;
    std::deque<uint16_t> ordem_;

    Bytes recibo(uint16_t sequencia) const {
        Bytes b = {0x1e, 0x80, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0xd0, 0xe9,
                   0xd0, 0xe9, 0, 0, 0xd0, 0xe9, 0xd8, 0xe9, 0, 0, 0, 0, 0, 0};
        por_le16(&b[2], sessao_);
        por_le16(&b[8], sequencia);
        por_le16(&b[10], sequencia);
        b[7] = xor_cabecalho(b.data());
        return b;
    }
};

// --- H.264 ----------------------------------------------------------------------------------

struct Nal {
    size_t inicio;     // where the start code begins, 00 00 01 or 00 00 00 01
    size_t cabecalho;  // the byte right after it
};

inline std::vector<Nal> achar_nals(const Bytes& b) {
    std::vector<Nal> r;
    for (size_t i = 0; i + 3 < b.size();) {
        if (b[i] || b[i + 1] || b[i + 2] != 1) {
            i++;
            continue;
        }
        r.push_back({i > 0 && b[i - 1] == 0 ? i - 1 : i, i + 3});
        i += 3;
    }
    return r;
}

// Where a copy of the live video can start so as to be decodable: at the parameters (SPS), at a full picture
// (IDR) or, with goggles that refresh the picture in strips and do not send IDR, at any unit, after a
// wait. Keeps the last SPS and PPS, which go in front of a start that does not bring them.
class InicioDaGravacao {
public:
    // Only the NALs that end inside the piece count: the one cut at the end would be incomplete.
    void observar(const Bytes& b) {
        const auto nals = achar_nals(b);
        for (size_t i = 0; i + 1 < nals.size(); i++) {
            const int tipo = b[nals[i].cabecalho] & 0x1f;
            if (tipo == SPS) sps_.assign(b.begin() + nals[i].inicio, b.begin() + nals[i + 1].inicio);
            if (tipo == PPS) pps_.assign(b.begin() + nals[i].inicio, b.begin() + nals[i + 1].inicio);
        }
    }

    // What is recorded first when the recording starts at this piece, or nothing, to wait for a better one.
    std::optional<Bytes> comecar(const Bytes& b, bool esperou) const {
        const auto nals = achar_nals(b);
        if (nals.empty()) return {};
        auto primeira = [&](int tipo) {
            return std::find_if(nals.begin(), nals.end(), [&](const Nal& n) { return (b[n.cabecalho] & 0x1f) == tipo; });
        };
        if (const auto sps = primeira(SPS); sps != nals.end()) return Bytes(b.begin() + sps->inicio, b.end());
        if (sps_.empty() || pps_.empty()) return {};
        const auto idr = primeira(IDR);
        if (idr == nals.end() && !esperou) return {};
        Bytes r = sps_;
        r.insert(r.end(), pps_.begin(), pps_.end());
        r.insert(r.end(), b.begin() + (idr != nals.end() ? idr->inicio : nals[0].inicio), b.end());
        return r;
    }

    const Bytes& sps() const { return sps_; }

private:
    static constexpr int IDR = 5, SPS = 7, PPS = 8;
    Bytes sps_, pps_;
};

struct Tamanho {
    int largura = 0, altura = 0;
    bool operator==(const Tamanho& o) const { return largura == o.largura && altura == o.altura; }
};

// The size of the goggles picture, from the SPS with the start code; empty if it is malformed or
// brings scaling matrices, which are not expected from them.
inline Tamanho tamanho_no_sps(const Bytes& sps) {
    size_t i = 0;
    while (i < sps.size() && sps[i] == 0) i++;
    i++;  // now at the NAL header
    if (i + 4 >= sps.size()) return {};
    Bytes rbsp;  // without the bytes that prevent a false start code
    for (size_t k = i + 1, zeros = 0; k < sps.size(); k++) {
        if (zeros >= 2 && sps[k] == 3) {
            zeros = 0;
            continue;
        }
        zeros = sps[k] == 0 ? zeros + 1 : 0;
        rbsp.push_back(sps[k]);
    }
    const int perfil = rbsp[0];
    size_t bit = 24;  // the profile, the constraints and the level
    bool acabou = false;
    auto ler = [&]() -> uint32_t {
        if (bit / 8 >= rbsp.size()) {
            acabou = true;
            return 0;
        }
        const uint32_t v = (rbsp[bit / 8] >> (7 - bit % 8)) & 1;
        bit++;
        return v;
    };
    auto exp = [&]() -> uint32_t {
        int zeros = 0;
        while (zeros < 31 && ler() == 0 && !acabou) zeros++;
        uint32_t v = 0;
        for (int k = 0; k < zeros; k++) v = (v << 1) | ler();
        return (1u << zeros) - 1 + v;
    };
    exp();  // seq_parameter_set_id
    uint32_t croma = 1;
    const int altos[] = {100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135};
    if (std::find(std::begin(altos), std::end(altos), perfil) != std::end(altos)) {
        croma = exp();
        if (croma == 3) ler();
        exp();
        exp();
        ler();
        if (ler()) return {};
    }
    exp();  // log2_max_frame_num
    switch (exp()) {  // pic_order_cnt_type
        case 0: exp(); break;
        case 1: {
            ler();
            exp();
            exp();
            const uint32_t n = std::min(exp(), 255u);
            for (uint32_t k = 0; k < n; k++) exp();
            break;
        }
    }
    exp();  // max_num_ref_frames
    ler();
    const int64_t colunas = int64_t(exp()) + 1, faixas = int64_t(exp()) + 1;
    const int so_quadros = (int)ler();
    if (!so_quadros) ler();
    ler();
    int64_t l = colunas * 16, a = faixas * 16 * (2 - so_quadros);
    if (ler()) {
        const int ux = croma == 1 || croma == 2 ? 2 : 1, uy = (croma == 1 ? 2 : 1) * (2 - so_quadros);
        const int64_t esquerda = exp(), direita = exp(), cima = exp(), baixo = exp();
        l -= ux * (esquerda + direita);
        a -= uy * (cima + baixo);
    }
    if (acabou || l < 16 || l > 8192 || a < 16 || a > 8192) return {};
    return {(int)l, (int)a};
}

// --- The recording --------------------------------------------------------------------------

struct Gravado {
    std::string caminho;
    uint64_t unidades = 0, perdidas = 0;  // perdidas: those the full queue left out
    std::string erro;                     // empty: the file is whole
};

// The H.264 as the goggles sent it, in an MP4, without recompressing. hybrid_fragmented leaves the file
// readable even if the app crashes, and makes it an ordinary MP4 at the end. The fragments are one second long, because
// goggles that refresh the picture in strips do not send IDR where to cut them. The times are those of arrival.
class Gravador {
public:
    bool abrir(const std::string& caminho, std::string& erro) {
        if (GetFileAttributesW(larga(caminho).c_str()) != INVALID_FILE_ATTRIBUTES) {
            erro = formatar(tr("the file %s already exists"), caminho.c_str());
            return false;
        }
        caminho_ = caminho;
        ffmpeg_.ao_reclamar = [this](const std::string& l) {
            std::lock_guard<std::mutex> g(m_);
            reclamacao_ = l;
        };
        comeco_ = agora();
        return ffmpeg_.abrir({L"-hide_banner", L"-loglevel", L"error", L"-use_wallclock_as_timestamps", L"1", L"-f", L"h264",
                              L"-i", L"pipe:0", L"-map", L"0:v:0", L"-c", L"copy", L"-movflags", L"+hybrid_fragmented",
                              L"-frag_duration", L"1000000", L"-f", L"mp4", larga(caminho)},
                             false, erro);
    }

    // Each piece of the video, in order, on the thread that receives.
    void oferecer(const Bytes& b, const InicioDaGravacao& inicio) {
        if (!comecou_) {
            auto primeiro = inicio.comecar(b, agora() - comeco_ >= ESPERA_S);
            if (!primeiro) return;
            comecou_ = true;
            if (!ffmpeg_.oferecer(std::move(*primeiro))) perdidas_++;
        } else if (!ffmpeg_.oferecer(b)) {
            perdidas_++;
        }
    }

    Gravado terminar() {
        if (!comecou_) ffmpeg_.matar();
        ffmpeg_.encerrar_entrada();
        const DWORD codigo = ffmpeg_.esperar(30000);
        Gravado r = {caminho_, ffmpeg_.escritas(), perdidas_, ""};
        std::lock_guard<std::mutex> g(m_);
        if (!comecou_) {
            r.erro = tr("the recording did not start: no video arrived that it could start from, and no file was kept");
            DeleteFileW(larga(caminho_).c_str());
        } else if (codigo) {
            r.erro = reclamacao_.empty() ? tr("the MP4 could not be finalized") : reclamacao_;
        }
        return r;
    }

private:
    static constexpr double ESPERA_S = 1;  // for a full picture to start at
    std::string caminho_, reclamacao_;
    std::mutex m_;
    double comeco_ = 0;
    bool comecou_ = false;
    uint64_t perdidas_ = 0;
    Ffmpeg ffmpeg_;  // last: its destructor still uses the rest
};

// --- The session ----------------------------------------------------------------------------

// Where the video comes from. Without host, from the goggles; with it, from one of the programs in testing/.
struct Origem {
    enum Tipo { TINKERGLASS, DJI };
    Tipo tipo = TINKERGLASS;
    std::string host;
    int porta = 0;

    const char* nome() const { return tipo == DJI ? "LiveView (DJI)" : "Screen Cast (Tinkerglass)"; }  // not translated
    bool na_rede_usb() const { return tipo == DJI && host.empty(); }

    // tinkerglass or dji, and @H:P after it.
    bool ler(const std::string& s) {
        const int qual = ler_ponta(s, {"tinkerglass", "dji"}, host, porta);
        if (qual >= 0) tipo = (Tipo)qual;
        return qual >= 0;
    }
};

struct Ajustes {
    Origem origem;
    double segundos = 0;  // 0: until asked to stop
    std::string arquivo;  // saves the H.264 received, as it came
    bool decodificar = true;
};

enum class Evento {
    INFO,
    PROCURANDO,  // no answer from the goggles, with the reason
    SEM_VIDEO,   // they answered, and the video does not come
    AO_VIVO,     // the video started, or came back
    PAROU,       // the video stopped, and is asked for again
    ERRO,
};

struct Medidas {  // of each second
    double t = 0, mbps = 0, unidades = 0, imagens = 0;
    uint64_t total_imagens = 0, perdidas = 0, atrasadas = 0;  // since the start
    Tamanho tamanho;                                          // of the picture the goggles send
};

// Runs on a thread of the caller, until it stops or an error with no way back. Meanwhile, the recordings start and
// end from another one.
class Sessao {
public:
    Ajustes o;
    std::atomic<bool> parar{false};
    // Called on the session threads.
    std::function<void(Evento, const std::string&)> avisar = [](Evento, const std::string&) {};
    std::function<void(const Medidas&)> medir = [](const Medidas&) {};
    // The picture in BGRA, 1920 x 1080. Whoever receives it may swap the vector for another.
    std::function<void(Bytes&)> imagem = [](Bytes&) {};
    std::function<void(const Gravado&)> ao_gravar = [](const Gravado&) {};

    ~Sessao() { parar_gravacao(); }

    int rodar() {
        HANDLE arquivo = INVALID_HANDLE_VALUE;
        if (!o.arquivo.empty()) {
            arquivo = CreateFileW(larga(o.arquivo).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (arquivo == INVALID_HANDLE_VALUE) {
                avisar(Evento::ERRO, formatar(tr("could not open the file %s"), o.arquivo.c_str()));
                return 1;
            }
        }
        std::string erro;
        Ffmpeg decodificador;
        std::thread leitor;
        std::atomic<bool> decodificador_caiu{false};
        if (o.decodificar) {
            decodificador.ao_reclamar = [this](const std::string& l) { avisar(Evento::INFO, formatar(tr("decoder: %s"), l.c_str())); };
            if (!decodificador.abrir({L"-hide_banner", L"-loglevel", L"error", L"-flags2", L"+showall", L"-threads", L"2",
                                      L"-probesize", L"65536", L"-analyzeduration", L"0", L"-f", L"h264", L"-r", L"60", L"-i",
                                      L"pipe:0", L"-an", L"-pix_fmt", L"bgra", L"-vf", L"scale=1920:1080", L"-fps_mode",
                                      L"passthrough", L"-f", L"rawvideo", L"pipe:1"},
                                     true, erro)) {
                if (arquivo != INVALID_HANDLE_VALUE) CloseHandle(arquivo);
                avisar(Evento::ERRO, erro);
                return 1;
            }
            leitor = std::thread([&] {
                Bytes b(BYTES_IMAGEM);
                while (decodificador.ler(b.data(), b.size())) {
                    imagens_++;
                    imagem(b);
                    b.resize(BYTES_IMAGEM);
                }
                decodificador_caiu = true;
            });
        }
        inicio_ = medido_ = agora();
        const int resultado = o.origem.tipo == Origem::DJI ? receber_da_dji(arquivo, decodificador, decodificador_caiu)
                                                           : receber_do_tinkerglass(arquivo, decodificador, decodificador_caiu);
        parar_gravacao();
        if (o.decodificar) {
            // With a time limit, the last pictures still come out. On request, there is no reason to wait for them, and
            // with no video at all ffmpeg would only complain of having nothing to decode.
            if (parar || !unidades_)
                decodificador.matar();
            else
                decodificador.encerrar_entrada();
            leitor.join();
            decodificador.esperar(5000);
        }
        if (arquivo != INVALID_HANDLE_VALUE) CloseHandle(arquivo);
        // i18n: a technical log line; a unit is one piece of the video stream
        avisar(Evento::INFO, formatar(tr("end: %llu units received, %llu lost, %llu pictures"), (unsigned long long)unidades_,
                                      (unsigned long long)perdidas_, (unsigned long long)imagens_.load()));
        return resultado;
    }

    // One recording at a time. The file starts when the video gives a place to start.
    bool gravar(const std::string& caminho, std::string& erro) {
        std::lock_guard<std::mutex> t(mg_);
        if (gravador_) {
            erro = tr("a recording is already in progress");
            return false;
        }
        auto g = std::make_unique<Gravador>();
        if (!g->abrir(caminho, erro)) return false;
        gravador_ = std::move(g);
        return true;
    }

    // Waits for the file to be ready, and tells how it turned out through ao_gravar.
    void parar_gravacao() {
        std::unique_ptr<Gravador> g;
        {
            std::lock_guard<std::mutex> t(mg_);
            g = std::move(gravador_);
        }
        if (g) ao_gravar(g->terminar());
    }

private:
    static constexpr double REPETIR_S = 1, PAROU_S = 2, SEM_VIDEO_S = 6;
    std::mutex mg_;
    std::unique_ptr<Gravador> gravador_;
    InicioDaGravacao comeco_do_video_;
    double inicio_ = 0;
    uint64_t unidades_ = 0, perdidas_ = 0, atrasadas_ = 0;
    std::atomic<uint64_t> imagens_{0};
    double medido_ = 0;  // the last measurement, and what there already was at it
    uint64_t bytes_medidos_ = 0, unidades_medidas_ = 0, imagens_medidas_ = 0;
    std::string ultimo_motivo_;  // the reason why no video comes is told once, and not at every request

    bool acabou() const { return parar || (o.segundos > 0 && agora() - inicio_ >= o.segundos); }

    void dormir(double s) const {
        for (const double ate = agora() + s; agora() < ate && !acabou();) Sleep(20);
    }

    void explicar(Evento e, const std::string& motivo) {
        if (motivo == ultimo_motivo_) return;
        ultimo_motivo_ = motivo;
        avisar(e, motivo);
    }

    // Once per second. The bytes and the losses are those from the start until now.
    void medir_na_hora(uint64_t bytes, uint64_t perdidas) {
        const double t = agora(), dt = t - medido_;
        if (dt < 1) return;
        const uint64_t imagens = imagens_;
        Medidas m;
        m.t = t - inicio_;
        m.mbps = (bytes - bytes_medidos_) * 8e-6 / dt;
        m.unidades = (unidades_ - unidades_medidas_) / dt;
        m.imagens = (imagens - imagens_medidas_) / dt;
        m.total_imagens = imagens;
        m.perdidas = perdidas;
        m.atrasadas = atrasadas_;
        m.tamanho = tamanho_no_sps(comeco_do_video_.sps());
        bytes_medidos_ = bytes;
        unidades_medidas_ = unidades_;
        imagens_medidas_ = imagens;
        medido_ = t;
        medir(m);
    }

    int decodificador_parou() {
        avisar(Evento::ERRO, tr("the decoder stopped working"));
        return 1;
    }

    // Screen Cast sends the video for as long as the goggles make it. If it stops after having given video, or the
    // goggles leave USB, it is opened again; if it did not even start, or was closed on the goggles, there is no insisting.
    int receber_do_tinkerglass(HANDLE arquivo, Ffmpeg& decodificador, const std::atomic<bool>& decodificador_caiu) {
        uint64_t bytes = 0;
        while (!acabou()) {
            tinkerglass::ScreenCast c;
            std::string erro;
            const Resultado r = c.conectar(o.origem.host, o.origem.porta, [this] { return acabou(); }, erro);
            if (acabou()) break;
            if (r == DESISTIR) {
                avisar(Evento::ERRO, erro);
                return 1;
            }
            if (r == TENTAR_DE_NOVO) {
                explicar(Evento::PROCURANDO, erro);
                dormir(REPETIR_S);
                continue;
            }
            avisar(Evento::INFO, c.descrever());
            bool houve_video = false, parado = true;
            double ultimo_video = agora();
            while (!acabou() && !c.fim()) {
                if (auto v = c.proxima(100)) {
                    ultimo_video = agora();
                    if (parado) {
                        parado = false;
                        houve_video = true;
                        ultimo_motivo_.clear();
                        avisar(Evento::AO_VIVO, tr("receiving the video from the goggles"));
                    }
                    bytes += v->size();
                    unidades_++;
                    distribuir(std::move(*v), arquivo, decodificador);
                }
                const double calado = agora() - ultimo_video;
                if (!parado && calado > PAROU_S) {
                    parado = true;
                    avisar(Evento::PAROU, tr("the video from the goggles stopped; Screen Cast is still open, waiting for it"));
                } else if (parado && calado > SEM_VIDEO_S) {
                    explicar(Evento::SEM_VIDEO, tr("Screen Cast opened, but the goggles are not sending the picture"));
                }
                if (decodificador_caiu) return decodificador_parou();
                medir_na_hora(bytes, perdidas_ + c.largadas());
            }
            perdidas_ += c.largadas();
            if (acabou()) break;
            if (c.fecharam_la() || (!houve_video && !c.saiu_do_usb())) {
                avisar(Evento::ERRO, c.motivo());
                return c.fecharam_la() ? 0 : 1;
            }
            if (houve_video)
                avisar(Evento::PAROU, formatar(tr("%s; trying again"), c.motivo().c_str()));  // i18n: %s is a whole sentence, the reason
            else
                explicar(Evento::PROCURANDO, c.motivo());
            c.fechar();
            dormir(REPETIR_S);
        }
        return 0;
    }

    // The socket is bound to the address of the PC on the goggles cable, so that nothing goes out over Wi-Fi. With
    // another target, the test one, it goes wherever Windows chooses, and connect binds it by itself.
    SOCKET abrir_socket(std::string& erro) const {
        sockaddr_in la = {}, ra = {};
        la.sin_family = ra.sin_family = AF_INET;
        const bool no_cabo = o.origem.na_rede_usb();
        const std::string host = no_cabo ? OCULOS : o.origem.host;
        ra.sin_port = htons((u_short)(no_cabo ? PORTA_LIVEVIEW : o.origem.porta));
        if (inet_pton(AF_INET, host.c_str(), &ra.sin_addr) != 1) {
            erro = formatar(tr("invalid address: %s"), host.c_str());
            return INVALID_SOCKET;
        }
        if (no_cabo) {
            la.sin_port = htons((u_short)PORTA_LOCAL);
            inet_pton(AF_INET, PC_NA_REDE_USB, &la.sin_addr);
        }
        SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        BOOL sim = TRUE;
        const int fila = 2 << 20;
        const DWORD prazo_ms = 100;
        setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char*)&sim, sizeof sim);
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char*)&fila, sizeof fila);
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&prazo_ms, sizeof prazo_ms);
        if ((no_cabo && bind(s, (sockaddr*)&la, sizeof la) == SOCKET_ERROR) || connect(s, (sockaddr*)&ra, sizeof ra) == SOCKET_ERROR) {
            const int e = WSAGetLastError();
            erro = e == WSAEADDRNOTAVAIL ? tr("the goggles USB network is not ready on this PC yet")
                 : e == WSAEADDRINUSE    ? tr("another program is already receiving LiveView from the goggles: close it")
                                         : formatar(tr("could not open the goggles network (Winsock %d)"), e);
            closesocket(s);
            return INVALID_SOCKET;
        }
        return s;
    }

    int receber_da_dji(HANDLE arquivo, Ffmpeg& decodificador, const std::atomic<bool>& decodificador_caiu) {
        Bytes b(65536);
        uint64_t bytes_antes = 0;  // of the sessions that are already over
        while (!acabou()) {
            std::string erro;
            const SOCKET s = abrir_socket(erro);
            if (s == INVALID_SOCKET) {
                explicar(Evento::PROCURANDO, erro);
                dormir(REPETIR_S);
                continue;
            }
            // One session with the goggles, until the video is missing for too long. The next one starts from scratch.
            Protocolo p;
            const Bytes cumprimento = p.cumprimento();
            bool confirmada = false, comecou = false, rede_caiu = false;
            double ultimo_pedido = -REPETIR_S, ultimo_video = agora();
            while (!acabou() && !rede_caiu) {
                const double t = agora();
                if (t - ultimo_video > (comecou ? PAROU_S : SEM_VIDEO_S)) break;
                if (!comecou && t - ultimo_pedido >= REPETIR_S) {
                    ultimo_pedido = t;
                    rede_caiu = send(s, (const char*)cumprimento.data(), (int)cumprimento.size(), 0) == SOCKET_ERROR;
                }
                const int n = rede_caiu ? SOCKET_ERROR : recv(s, (char*)b.data(), (int)b.size(), 0);
                if (n == SOCKET_ERROR) {
                    const int e = WSAGetLastError();
                    if (e != WSAETIMEDOUT) {
                        rede_caiu = true;
                        if (!comecou)
                            explicar(Evento::PROCURANDO,
                                     e == WSAECONNRESET ? tr("the goggles are on the USB network, but their LiveView is not answering yet")
                                                        : formatar(tr("the goggles network failed (Winsock %d)"), e));
                    }
                } else {
                    Recebido r = p.receber(b.data(), (size_t)n);
                    confirmada = confirmada || r.confirmada;
                    if (r.recibo) send(s, (const char*)r.recibo->data(), (int)r.recibo->size(), 0);
                    if (r.video) {
                        ultimo_video = agora();
                        if (!comecou) {
                            comecou = true;
                            ultimo_motivo_.clear();
                            avisar(Evento::AO_VIVO, tr("receiving the video from the goggles"));
                        }
                        unidades_++;
                        distribuir(std::move(*r.video), arquivo, decodificador);
                    }
                }
                if (decodificador_caiu) {
                    closesocket(s);
                    return decodificador_parou();
                }
                medir_na_hora(bytes_antes + p.bytes_de_video, perdidas_ + p.incompletas);
            }
            closesocket(s);
            bytes_antes += p.bytes_de_video;
            perdidas_ += p.incompletas;
            if (acabou()) break;
            if (comecou)
                avisar(Evento::PAROU, tr("the video from the goggles stopped; asking for it again"));
            else if (!rede_caiu && confirmada)
                explicar(Evento::SEM_VIDEO, tr("the goggles answered but are not sending the video: turn on LiveView sharing on them"));
            else if (!rede_caiu)
                // With the network ready on the PC, the goggles adapter may have hung, and only the cable brings it back.
                explicar(Evento::PROCURANDO, o.origem.na_rede_usb() ? tr("no answer from the goggles on the USB network: unplug the cable and plug it back in")
                                                                    : formatar(tr("no answer from %s"), o.origem.host.c_str()));
            if (rede_caiu) dormir(REPETIR_S);
        }
        return 0;
    }

    void distribuir(Bytes v, HANDLE arquivo, Ffmpeg& decodificador) {
        comeco_do_video_.observar(v);
        {
            std::lock_guard<std::mutex> t(mg_);
            if (gravador_) gravador_->oferecer(v, comeco_do_video_);
        }
        DWORD n = 0;
        if (arquivo != INVALID_HANDLE_VALUE) WriteFile(arquivo, v.data(), (DWORD)v.size(), &n, nullptr);
        if (o.decodificar && !decodificador.oferecer(std::move(v))) atrasadas_++;
    }
};

}  // namespace liveview
