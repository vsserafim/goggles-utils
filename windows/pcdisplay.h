// pcdisplay.h: the VTX output to PC Display on Tinkerglass, over a channel of tinkerglass.h: protobuf records,
// with the video from here and the times from there.
//
// It was written from docs/protocol/bridge.md of eyepiece-pc, at version 4 of the protocol, without any code
// from it or from PC Display, which are AGPL. Only the messages that VTX uses are here.

#pragma once

#include "tinkerglass.h"

#include <deque>

namespace tinkerglass {

// --- PC Display -----------------------------------------------------------------------------

inline constexpr uint32_t PROTOCOLO_DO_PC_DISPLAY = 4;
inline constexpr size_t MAIOR_REGISTRO = 4 << 20;

inline Bytes registro(const Escritor& envelope) {
    const uint32_t n = (uint32_t)envelope.b.size();
    Bytes r = {(uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n};
    r.insert(r.end(), envelope.b.begin(), envelope.b.end());
    return r;
}
// With nothing inside: H.264, a single image for both eyes and in the whole frame. These are the zeros of each field.
inline Bytes configurar(uint32_t id) { return registro(Escritor().texto(1, std::to_string(id)).mensagem(65, Escritor())); }
inline Bytes sinal(uint64_t pc_us) { return registro(Escritor().mensagem(51, Escritor().numero(1, pc_us))); }
inline Bytes encerrar() { return registro(Escritor().mensagem(52, Escritor().numero(1, 2))); }
inline Bytes video(uint64_t pc_us, bool inteiro, const uint8_t* d, size_t n) {
    Escritor v;
    v.b.reserve(n + 32);
    v.numero(1, pc_us).numero(3, inteiro).dados(4, d, n);
    return registro(Escritor().mensagem(50, v));
}

struct DoPcDisplay {
    enum Tipo { OUTRA, INFORMACAO, CONFIGURADO, SINAL, QUADRO, LINHA };
    Tipo tipo = OUTRA;
    uint32_t versao = 0, largura = 0, altura = 0, decodificador = 0;  // INFORMACAO
    uint32_t situacao = 0;                                            // CONFIGURADO: 0, ready
    uint64_t pc_us = 0, oculos_us = 0;                                // SINAL, and QUADRO: when it reached the screen
    uint32_t decodificar_us = 0, perdidos = 0;                        // QUADRO
    std::string texto;
};

inline DoPcDisplay ler_do_pc_display(const uint8_t* p, size_t n) {
    DoPcDisplay r;
    for (Leitor e(p, n); e.proximo();) {
        if (e.campo == 59) r.tipo = DoPcDisplay::INFORMACAO;
        else if (e.campo == 66) r.tipo = DoPcDisplay::CONFIGURADO;
        else if (e.campo == 57) r.tipo = DoPcDisplay::SINAL;
        else if (e.campo == 58) r.tipo = DoPcDisplay::QUADRO;
        else if (e.campo == 32) r.tipo = DoPcDisplay::LINHA;
        else continue;
        for (Leitor c = e.dentro(); c.proximo();) {
            const uint32_t v = (uint32_t)c.numero;
            switch (r.tipo) {
                case DoPcDisplay::INFORMACAO:
                    if (c.campo == 1) r.versao = v;
                    if (c.campo == 2) r.largura = v;
                    if (c.campo == 3) r.altura = v;
                    if (c.campo == 4) r.decodificador = v;
                    break;
                case DoPcDisplay::CONFIGURADO:
                    if (c.campo == 2) r.situacao = v;
                    break;
                case DoPcDisplay::SINAL:
                    if (c.campo == 1) r.pc_us = c.numero;
                    if (c.campo == 2) r.oculos_us = c.numero;
                    break;
                case DoPcDisplay::QUADRO:
                    if (c.campo == 1) r.pc_us = c.numero;
                    if (c.campo == 3) r.oculos_us = c.numero;
                    if (c.campo == 4) r.decodificar_us = v;
                    if (c.campo == 7) r.perdidos = v;
                    break;
                case DoPcDisplay::LINHA:
                    if (c.campo == 1) r.texto = c.texto();
                    break;
                default: break;
            }
        }
    }
    return r;
}

// --- The diagnostics of the goggles ---------------------------------------------------------

inline double mediana(std::vector<double>& v, double onde = 0.5) {
    if (v.empty()) return 0;
    const size_t i = std::min(v.size() - 1, (size_t)(v.size() * onde));
    std::nth_element(v.begin(), v.begin() + (ptrdiff_t)i, v.end());
    return v[i];
}

// The clock of the goggles seen from here: the difference comes from the signal that came back the fastest
// among the latest ones, because the two clocks drift apart during a transmission.
struct RelogioDosOculos {
    std::deque<std::pair<double, double>> sinais;  // the round trip and the difference, in us

    void sinal(uint64_t mandado_us, uint64_t oculos_us, uint64_t agora_us) {
        const double ida_e_volta = (double)(agora_us - mandado_us);
        sinais.push_back({ida_e_volta, (double)oculos_us - ((double)mandado_us + ida_e_volta / 2)});
        if (sinais.size() > 8) sinais.pop_front();
    }
    bool certo() const { return !sinais.empty(); }
    double diferenca() const { return std::min_element(sinais.begin(), sinais.end())->second; }
};

struct Diagnostico {
    RelogioDosOculos relogio;
    double desde = 0;
    uint32_t perdidos = 0, perdidos_antes = 0;
    uint64_t quadros = 0;
    std::vector<double> decodificar, ate_a_tela;  // in ms

    void quadro(const DoPcDisplay& q) {
        quadros++;
        perdidos = q.perdidos;
        decodificar.push_back(q.decodificar_us / 1e3);
        if (relogio.certo()) ate_a_tela.push_back(((double)q.oculos_us - relogio.diferenca() - (double)q.pc_us) / 1e3);
    }

    // What happened since the last call; nao_sairam is the frames that did not even leave the PC. Empty if
    // there was no frame at all.
    std::string texto(double t, uint64_t nao_sairam) {
        const double dt = t - desde;
        desde = t;
        std::string s;
        if (!decodificar.empty() && dt > 0) {
            const double fps = (double)decodificar.size() / dt;
            // i18n: the screen is the one in the goggles
            s = ate_a_tela.empty() ? formatar(tr("%.1f fps on screen, decoded in %.1f ms"), fps, mediana(decodificar))
                                   // i18n: the screen is the one in the goggles; the last value is what 95 % of the frames took at most
                                   : formatar(tr("%.1f fps on screen, decoded in %.1f ms, from sending to screen %.1f ms (95 %% within %.1f)"), fps,
                                              mediana(decodificar), mediana(ate_a_tela), mediana(ate_a_tela, 0.95));
        }
        const uint64_t n = perdidos - perdidos_antes + nao_sairam;
        if (n) {
            const std::string perdas = formatar(tr_n("%llu frame lost", "%llu frames lost", n), (unsigned long long)n);
            s = s.empty() ? perdas : formatar(tr("%s, %s"), s.c_str(), perdas.c_str());  // i18n: the stats above, and the frames lost
        }
        perdidos_antes = perdidos;
        decodificar.clear();
        ate_a_tela.clear();
        return s;
    }
};

// --- The session ----------------------------------------------------------------------------

// The -1 is the single-session PC Display: it ends with the session, and the goggles go back to their menu.
inline constexpr Mod PC_DISPLAY = {"pcdisplay", "-1", "PC Display", 15000};

struct PcDisplay : Saida, private Ouvinte {
    // Without host, over USB; with it, over TCP, for the tests.
    PcDisplay(std::string h, int p) : host(std::move(h)), porta(p) {}
    ~PcDisplay() override { fechar(); }

    bool bt709() const override { return true; }  // the one that their client sends
    std::string descrever() const override {
        return host.empty() ? formatar(tr("connected to PC Display on Tinkerglass %s, over USB"), link->versao().c_str())
                            : formatar(tr("connected to PC Display on Tinkerglass %s, at %s:%d"), link->versao().c_str(), host.c_str(), porta);
    }
    std::string motivo() override {
        std::lock_guard<std::mutex> g(mtx);
        return por_que_caiu;
    }
    bool encerrada() const override { return fechou_la; }

    Resultado conectar(int, const std::function<bool()>& desistir, std::string& erro) override {
        fechar();
        limpar();
        Resultado r = Link::abrir(host, porta, desistir, link, erro);
        if (r != CONECTADA) return r;
        r = combinar(desistir, erro);
        if (r == CONECTADA) {
            {
                std::lock_guard<std::mutex> g(mtx);
                diag.desde = agora();  // the stats count from the video, and not from when the search for the goggles began
            }
            escritor = std::thread([this] { escrever(); });
        } else {
            fechar();
        }
        return r;
    }

    void fechar() override {
        if (!link) return;
        {
            std::lock_guard<std::mutex> g(mtx);
            fechando = true;
            fila.clear();
        }
        mudou.notify_all();
        if (escritor.joinable()) escritor.join();
        // encerrar gives the goggles their menu back right away; without it, PC Display only gives up after 5 s of silence.
        if (!caiu && link->mandar(*this, encerrar())) esperar(1.0, [] { return false; }, [this] { return fechou_la.load(); });
        link->largar(*this);
        link.reset();
    }

    // Only puts it in the queue: the one that waits for USB is the other thread, and the pace of the sending
    // does not depend on it. With four frames waiting, the next ones are dropped until an IDR, because each one
    // depends on the one before.
    bool mandar(const uint8_t* d, uint32_t n, bool inteiro) override {
        {
            std::lock_guard<std::mutex> g(mtx);
            if (caiu) return false;
            if (fila.size() >= 4 || (falta_inteiro && !inteiro)) {
                falta_inteiro = true;
                nao_sairam++;
                return true;
            }
            falta_inteiro = false;
            fila.push_back(video(agora_us(), inteiro, d, n));
        }
        mudou.notify_all();
        return true;
    }
    bool quer_inteiro() override {
        std::lock_guard<std::mutex> g(mtx);
        return falta_inteiro && fila.size() < 4;
    }

    void diagnosticar(std::string& texto, std::vector<std::string>& linhas) override {
        std::lock_guard<std::mutex> g(mtx);
        texto = diag.texto(agora(), nao_sairam - nao_sairam_antes);
        nao_sairam_antes = nao_sairam;
        linhas.swap(novas);
        novas.clear();
    }
    std::string resumo() override {
        std::lock_guard<std::mutex> g(mtx);
        return formatar(tr_n("the goggles showed %llu frame and lost %llu; %llu never left the PC",
                             "the goggles showed %llu frames and lost %llu; %llu never left the PC", mostrados + diag.quadros),
                        (unsigned long long)(mostrados + diag.quadros), (unsigned long long)(perdidos + diag.perdidos),
                        (unsigned long long)nao_sairam);
    }

private:
    const std::string host;
    const int porta;
    std::shared_ptr<Link> link;
    std::thread escritor;
    std::mutex mtx;
    std::condition_variable mudou;
    bool fechando = false, falta_inteiro = false;
    std::deque<Bytes> fila;  // the videos waiting for USB
    uint64_t nao_sairam = 0, nao_sairam_antes = 0;  // of all the connections
    uint64_t mostrados = 0, perdidos = 0;           // of the previous ones: diag only counts the current one
    std::atomic<bool> fechou_la{false};             // PC Display exited, with the goggles still connected
    std::string por_que_caiu;
    std::vector<std::string> novas;
    Diagnostico diag;
    double ouvido = 0;  // when PC Display last said something
    std::optional<uint32_t> situacao;  // the answer to configurar
    std::optional<DoPcDisplay> informacao;
    SeparadorDeRegistros registros{MAIOR_REGISTRO};

    static uint64_t agora_us() { return (uint64_t)(agora() * 1e6); }

    void limpar() {
        caiu = false;
        fechou_la = false;
        fechando = falta_inteiro = false;
        mostrados += diag.quadros;
        perdidos += diag.perdidos;
        por_que_caiu.clear();
        fila.clear();
        novas.clear();
        diag = Diagnostico();
        situacao.reset();
        informacao.reset();
        registros = SeparadorDeRegistros(MAIOR_REGISTRO);
    }

    void cair(const std::string& por_que) {
        {
            std::lock_guard<std::mutex> g(mtx);
            if (caiu) return;
            por_que_caiu = por_que;
            caiu = true;
        }
        mudou.notify_all();
    }

    // Waits until the condition holds. false means the deadline, a drop or giving up.
    template <class F>
    bool esperar(double prazo_s, const std::function<bool()>& desistir, F pronto) {
        std::unique_lock<std::mutex> g(mtx);
        for (const double ate = agora() + prazo_s; !pronto();) {
            if (caiu || agora() >= ate || desistir()) return false;
            mudou.wait_for(g, std::chrono::milliseconds(50));
        }
        return true;
    }

    Resultado combinar(const std::function<bool()>& desistir, std::string& erro) {
        const Resultado r = link->abrir_canal(PC_DISPLAY, *this, desistir, erro);
        if (r != CONECTADA) return r;
        // From here on, it is only worth trying again if the goggles left USB: each attempt opens PC Display on them.
        auto falhou = [&](const std::string& o_que) {
            const std::string m = motivo();
            erro = m.empty() ? o_que : formatar(tr("%s: %s"), o_que.c_str(), m.c_str());  // i18n: what went wrong, and why
            return caiu && !fechou_la ? TENTAR_DE_NOVO : DESISTIR;
        };
        link->mandar(*this, sinal(agora_us()));
        if (!esperar(5, desistir, [&] { return informacao.has_value(); })) return falhou(tr("PC Display opened, but did not introduce itself"));
        if (informacao->versao != PROTOCOLO_DO_PC_DISPLAY) {
            erro = formatar(tr("PC Display on the goggles speaks protocol %u, and VTX speaks %u: update %s"), informacao->versao,
                            PROTOCOLO_DO_PC_DISPLAY, informacao->versao < PROTOCOLO_DO_PC_DISPLAY ? "PC Display" : "Goggles Utils");
            return DESISTIR;
        }
        if (informacao->largura != (uint32_t)LARGURA || informacao->altura != (uint32_t)ALTURA) {
            erro = formatar(tr("PC Display asks for %u × %u images, and VTX only sends %d × %d"), informacao->largura, informacao->altura,
                            LARGURA, ALTURA);
            return DESISTIR;
        }
        link->mandar(*this, configurar(1));
        if (!esperar(5, desistir, [&] { return situacao.has_value(); })) return falhou(tr("PC Display did not confirm the video"));
        if (*situacao != 0) return falhou(formatar(tr("PC Display refused the video (status %u)"), *situacao));
        return CONECTADA;
    }

    void chegou(const Bytes& pedaco) override {
        if (!registros.alimentar(pedaco, [this](const uint8_t* p, size_t n) { ao_registro(ler_do_pc_display(p, n)); }))
            cair(tr("PC Display answered outside the protocol"));
    }

    void acabou(bool o_link, const std::string& por_que) override {
        if (!o_link) fechou_la = true;
        cair(o_link ? por_que : tr("PC Display was closed on the goggles"));
    }

    void ao_registro(const DoPcDisplay& m) {
        {
            std::lock_guard<std::mutex> g(mtx);
            ouvido = agora();
            if (m.tipo == DoPcDisplay::INFORMACAO) informacao = m;
            if (m.tipo == DoPcDisplay::CONFIGURADO) situacao = m.situacao;
            if (m.tipo == DoPcDisplay::SINAL) diag.relogio.sinal(m.pc_us, m.oculos_us, agora_us());
            if (m.tipo == DoPcDisplay::QUADRO) diag.quadro(m);
            if (m.tipo == DoPcDisplay::LINHA && novas.size() < 20) novas.push_back(m.texto);
        }
        mudou.notify_all();
    }

    // Sends the videos in the queue and, every second, the signal, which tells the goggles that the PC is still
    // here and sets the clocks right. Five seconds without an answer are a drop.
    void escrever() {
        double proximo_sinal = 0;
        for (;;) {
            Bytes b;
            {
                std::unique_lock<std::mutex> g(mtx);
                mudou.wait_for(g, std::chrono::milliseconds(200), [&] { return fechando || caiu || !fila.empty() || agora() >= proximo_sinal; });
                if (fechando || caiu) return;
                if (agora() - ouvido > 5) {
                    g.unlock();
                    return cair(tr("the goggles stopped responding"));
                }
                if (agora() >= proximo_sinal) {
                    b = sinal(agora_us());
                    proximo_sinal = agora() + 1;
                } else if (!fila.empty()) {
                    b = std::move(fila.front());
                    fila.pop_front();
                }
            }
            if (!b.empty() && !link->mandar(*this, b)) return;
        }
    }
};

}  // namespace tinkerglass
