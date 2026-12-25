// screencast.h: the LiveView source on Tinkerglass, the Screen Cast mod, over a channel of tinkerglass.h. It is
// the H.264 that the goggles already encode for the phone app, with the OSD, without going through their
// network or depending on the sharing being on.
//
// The channel carries records with the size in front, a four-letter tag and numbers from the highest byte to
// the lowest. The PC introduces itself with a HELO, the mod answers with an INFO, sends a FRAM for each access
// unit and a STAT per second, and says in a DONE why it ended. It was written from this description, at version
// 5 of the protocol, without any code from Screen Cast, which is AGPL.

#pragma once

#include "tinkerglass.h"

#include <deque>
#include <random>

namespace tinkerglass {

inline constexpr uint32_t PROTOCOLO_DO_SCREEN_CAST = 5;
inline constexpr size_t MAIOR_REGISTRO_DO_SCREEN_CAST = 16 << 20;

inline void por_be32(Bytes& b, uint32_t v) {
    for (int d = 24; d >= 0; d -= 8) b.push_back((uint8_t)(v >> d));
}
inline uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

inline Bytes registro_do_screen_cast(const char* marca, std::initializer_list<uint32_t> numeros = {}) {
    Bytes b;
    por_be32(b, (uint32_t)(4 + 4 * numeros.size()));
    b.insert(b.end(), marca, marca + 4);
    for (uint32_t n : numeros) por_be32(b, n);
    return b;
}
// The 1 is the H.264 of LiveView, which comes in the size and at the rate of the goggles: the last two have to be zero.
inline Bytes pedir_o_liveview(uint32_t numero) { return registro_do_screen_cast("HELO", {PROTOCOLO_DO_SCREEN_CAST, numero, 1, 0, 0}); }
inline Bytes encerrar_o_screen_cast() { return registro_do_screen_cast("QUIT"); }

struct DoScreenCast {
    enum Tipo { OUTRA, INFORMACAO, VIDEO, MEDIDAS, FIM };
    Tipo tipo = OUTRA;
    uint32_t versao = 0, numero = 0;  // INFORMACAO: numero is the one from our HELO
    uint32_t largadas = 0;            // MEDIDAS: the units that did not fit through USB in that second
    const uint8_t* dados = nullptr;   // VIDEO: one access unit, in Annex B, inside the record
    size_t tamanho = 0;
    std::string texto;                // FIM: why
};

inline DoScreenCast ler_do_screen_cast(const uint8_t* p, size_t n) {
    DoScreenCast r;
    auto e = [&](const char* marca, size_t corpo) { return n >= 4 + corpo && !memcmp(p, marca, 4); };
    if (e("INFO", 24)) {
        r.tipo = DoScreenCast::INFORMACAO;
        r.versao = be32(p + 4);
        r.numero = be32(p + 8);
    } else if (e("FRAM", 13)) {  // the time, the sequence and, after them, the video
        r.tipo = DoScreenCast::VIDEO;
        r.dados = p + 16;
        r.tamanho = n - 16;
    } else if (e("STAT", 52)) {
        r.tipo = DoScreenCast::MEDIDAS;
        r.largadas = be32(p + 24);
    } else if (e("DONE", 0)) {
        r.tipo = DoScreenCast::FIM;
        r.texto.assign((const char*)p + 4, n - 4);
    }
    return r;
}

// The deadline is long because it may first have to end a transmission over the network.
inline constexpr Mod SCREEN_CAST = {"screencast", "", "Screen Cast", 30000};

class ScreenCast : private Ouvinte {
public:
    ~ScreenCast() { fechar(); }

    // Without host, over USB; with it, over TCP, for the tests.
    Resultado conectar(const std::string& host, int porta, const Desistir& desistir, std::string& erro) {
        Resultado r = Link::abrir(host, porta, desistir, link, erro);
        if (r != CONECTADA) return r;
        r = link->abrir_canal(SCREEN_CAST, *this, desistir, erro);
        if (r != CONECTADA) return r;
        numero = std::random_device{}();
        link->mandar(*this, pedir_o_liveview(numero));
        std::unique_lock<std::mutex> g(mtx);
        for (const double ate = agora() + 5; !versao && !fim_ && agora() < ate && !desistir();) mudou.wait_for(g, std::chrono::milliseconds(50));
        if (!versao) {
            erro = tr("Screen Cast opened, but did not introduce itself");
            if (!motivo_.empty()) erro = formatar(tr("%s: %s"), erro.c_str(), motivo_.c_str());  // i18n: what went wrong, and why
            return caiu ? TENTAR_DE_NOVO : DESISTIR;
        }
        if (*versao != PROTOCOLO_DO_SCREEN_CAST) {
            erro = formatar(tr("Screen Cast on the goggles speaks protocol %u, and Goggles Utils speaks %u: update %s"), *versao,
                            PROTOCOLO_DO_SCREEN_CAST, *versao < PROTOCOLO_DO_SCREEN_CAST ? "Screen Cast" : "Goggles Utils");
            return DESISTIR;
        }
        return CONECTADA;
    }

    // The next unit, waiting a little for it.
    std::optional<Bytes> proxima(int ms) {
        std::unique_lock<std::mutex> g(mtx);
        mudou.wait_for(g, std::chrono::milliseconds(ms), [this] { return fim_ || !unidades.empty(); });
        if (unidades.empty()) {
            // Its stats arrive every second, with or without video.
            if (!fim_ && agora() - ouvido > 5) terminar(true, tr("the goggles stopped responding"));
            return {};
        }
        Bytes b = std::move(unidades.front());
        unidades.pop_front();
        return b;
    }

    bool fim() {  // and everything that came before has already been taken
        std::lock_guard<std::mutex> g(mtx);
        return fim_ && unidades.empty();
    }
    std::string motivo() {
        std::lock_guard<std::mutex> g(mtx);
        return motivo_;
    }
    bool saiu_do_usb() const { return caiu; }     // or the goggles went silent: Screen Cast did not say that it ended
    bool fecharam_la() const { return fecharam; }  // the person with the goggles closed it
    uint64_t largadas() const { return largadas_; }
    std::string descrever() const { return formatar(tr("connected to Screen Cast on Tinkerglass %s"), link->versao().c_str()); }

    void fechar() {
        if (!link) return;
        {
            std::unique_lock<std::mutex> g(mtx);
            if (versao && !fim_) {  // before introducing itself, it has nothing to end
                g.unlock();
                link->mandar(*this, encerrar_o_screen_cast());
                g.lock();
                mudou.wait_for(g, std::chrono::seconds(1), [this] { return fim_; });
            }
        }
        link->largar(*this);
        link.reset();
    }

private:
    std::shared_ptr<Link> link;
    std::mutex mtx;
    std::condition_variable mudou;
    uint32_t numero = 0;
    std::optional<uint32_t> versao;  // that of its protocol, once it has introduced itself
    std::deque<Bytes> unidades;      // no limit: whoever takes them only hands them out, without waiting for anyone
    bool fim_ = false, comecou = false;
    std::atomic<bool> caiu{false}, fecharam{false};
    std::atomic<uint64_t> largadas_{0};
    std::string motivo_;
    double ouvido = agora();
    SeparadorDeRegistros registros{MAIOR_REGISTRO_DO_SCREEN_CAST};

    // With mtx. The first reason is the one that counts: after the DONE, the channel closes too.
    void terminar(bool o_link, const std::string& por_que) {
        if (fim_) return;
        fim_ = true;
        caiu = o_link;
        motivo_ = por_que;
    }

    void chegou(const Bytes& pedaco) override {
        {
            std::lock_guard<std::mutex> g(mtx);
            ouvido = agora();
            if (!registros.alimentar(pedaco, [this](const uint8_t* p, size_t n) { ao_registro(ler_do_screen_cast(p, n)); }))
                terminar(false, tr("Screen Cast answered outside the protocol"));
        }
        mudou.notify_all();
    }

    void acabou(bool o_link, const std::string& por_que) override {
        {
            std::lock_guard<std::mutex> g(mtx);
            terminar(o_link, o_link ? por_que : formatar(tr("Screen Cast stopped on the goggles: %s"), por_que.c_str()));
        }
        mudou.notify_all();
    }

    void ao_registro(const DoScreenCast& m) {
        if (m.tipo == DoScreenCast::INFORMACAO && m.numero == numero) versao = m.versao;
        if (!versao) return;  // what comes before is from another session
        if (m.tipo == DoScreenCast::VIDEO) {
            unidades.emplace_back(m.dados, m.dados + m.tamanho);
        } else if (m.tipo == DoScreenCast::MEDIDAS) {
            // Those of the first second count what was dropped while waiting for a full picture to start from.
            if (comecou) largadas_ += m.largadas;
            comecou = true;
        } else if (m.tipo == DoScreenCast::FIM) {
            fecharam = m.texto == "the bridge was stopped";
            terminar(false, fecharam ? tr("Screen Cast was closed on the goggles")
                                     : formatar(tr("Screen Cast stopped on the goggles: %s"), m.texto.c_str()));
        }
    }
};

}  // namespace tinkerglass
