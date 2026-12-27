// visor.h: the VTX output to PC Sim on Visor, over TCP, on the USB network of the goggles. The protocol is in
// the header of testing/pcsimtx.py, the Python prototype that came before, with the simulated receiver. PC Sim on
// Tinkerglass, on Goggles N3, speaks the same one; it sends no VSCAN, so its Scanout stays at "--".

#pragma once

#include "usb_network.h"
#include "output.h"

#include <mstcpip.h>

#include <cstring>
#include <mutex>
#include <sstream>
#include <thread>

inline constexpr int PORTA_PCSIM = 9153;

// The handshake, compatible with VisorSim's: "VMS2" with 1 added to the last byte when asking for the
// diagnostics ("VMS3"), plus width, height and frames per second, all uint32 little-endian.
inline void cumprimento(uint8_t saida[16], int fps, bool diagnostico) {
    const uint32_t v[4] = {0x32534d56u + (diagnostico ? (1u << 24) : 0u), (uint32_t)LARGURA,
                           (uint32_t)ALTURA, (uint32_t)fps};
    memcpy(saida, v, sizeof v);
}

// The diagnostic lines, as the goggles send them to VisorSim: "VSCAN t scanouts !" and "VHUD t frames bytes
// planes drops !", cumulative counters with the instant t in ms, and "VHUD OFF !". VisorSim matches the VSCAN
// with the VHUD of the same t and works out the rates between two VHUD, in the text it shows; this one does the
// same math.
struct Diagnostico {
    bool anterior = false;
    int64_t t = 0, quadros = 0, bytes = 0, planos = -1, perdas = -1, varreduras = -1;
    int64_t scan_t = 0, scan_n = -1;
    std::string texto;
    bool hud_desligado = false;

    bool linha(const std::string& s) {
        if (s == "VHUD OFF !") {
            hud_desligado = true;
            return true;
        }
        std::istringstream in(s);
        std::string marca, fim, sobra;
        int64_t a = 0;
        if (!(in >> marca >> a) || a <= 0) return false;
        if (marca == "VSCAN") {
            int64_t n = 0;
            if (!(in >> n >> fim) || fim != "!" || (in >> sobra) || n < -1) return false;
            scan_t = a;
            scan_n = n;
            return true;
        }
        int64_t q = 0, b = 0, p = 0, d = 0;
        if (marca != "VHUD" || !(in >> q >> b >> p >> d >> fim) || fim != "!" || (in >> sobra)) return false;
        if (q < 0 || b < 0 || p < -1 || d < -1) return false;
        const int64_t v = scan_t == a ? scan_n : -1;
        scan_t = 0;
        scan_n = -1;
        hud_desligado = false;
        const int64_t dt = a - t;
        if (anterior && dt >= 1 && dt <= 4000 && q >= quadros && b >= bytes) {
            const double k = 1000.0 / double(dt);
            auto taxa = [k](int64_t atual, int64_t antes) {
                if (antes < 0 || atual < antes) return std::string("--");
                return formatar("%.1f", double(atual - antes) * k);
            };
            texto = formatar("RX %.1f fps   %.1f Mb/s   Plane %s fps   Scanout %s Hz   Drops %s/s",
                             double(q - quadros) * k, double(b - bytes) * k * 8e-6, taxa(p, planos).c_str(),
                             taxa(v, varreduras).c_str(), taxa(d, perdas).c_str());
        }
        anterior = true;
        t = a;
        quadros = q;
        bytes = b;
        planos = p;
        perdas = d;
        varreduras = v;
        return true;
    }
};

struct Visor : Saida {
    std::string host;
    int porta;
    bool com_diagnostico;
    const char* refused;  // what to say when nobody listens on the port: how to open the receiver, in English

    Visor(std::string h, int p, bool d, const char* r) : host(std::move(h)), porta(p), com_diagnostico(d), refused(r) {}
    ~Visor() override { fechar(); }

    std::string descrever() const override {
        // i18n: R is the letter the goggles answer the handshake with
        return formatar(com_diagnostico ? tr("connected to %s:%d, R received, with diagnostics") : tr("connected to %s:%d, R received"),
                        host.c_str(), porta);
    }

    void diagnosticar(std::string& texto, std::vector<std::string>& primeiras) override {
        std::lock_guard<std::mutex> g(mtx);
        primeiras.swap(novas);
        novas.clear();
        texto = diag.texto;
    }

    std::string resumo() override {
        std::lock_guard<std::mutex> g(mtx);
        return formatar(tr_n("the goggles sent %llu line, %llu malformed", "the goggles sent %llu lines, %llu malformed", linhas),
                        (unsigned long long)linhas, (unsigned long long)linhas_estranhas);
    }

    void fechar() override {
        if (s != INVALID_SOCKET) {
            shutdown(s, SD_BOTH);
            closesocket(s);
            s = INVALID_SOCKET;
        }
        if (leitor.joinable()) leitor.join();
    }

    Resultado conectar(int fps, const std::function<bool()>&, std::string& erro) override {
        fechar();
        caiu = false;
        addrinfo dica = {};
        dica.ai_family = AF_INET;
        dica.ai_socktype = SOCK_STREAM;
        dica.ai_protocol = IPPROTO_TCP;
        addrinfo* r = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(porta).c_str(), &dica, &r) != 0 || !r) {
            erro = formatar(tr("invalid address: %s"), host.c_str());
            return DESISTIR;
        }
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        u_long sem_bloquear = 1;
        ioctlsocket(s, FIONBIO, &sem_bloquear);
        // Windows insists on a closed port for 2 s before reporting the refusal, longer than the wait below, and what
        // to open on the goggles would never be said. The one who insists is the engine, which calls this again.
        TCP_INITIAL_RTO_PARAMETERS once = {TCP_INITIAL_RTO_UNSPECIFIED_RTT, TCP_INITIAL_RTO_NO_SYN_RETRANSMISSIONS};
        DWORD unused = 0;
        WSAIoctl(s, SIO_TCP_INITIAL_RTO, &once, sizeof once, nullptr, 0, &unused, nullptr, nullptr);
        int rc = connect(s, r->ai_addr, (int)r->ai_addrlen);
        freeaddrinfo(r);
        if (rc == SOCKET_ERROR && WSAGetLastError() != WSAEWOULDBLOCK) {
            erro = formatar(tr("the connection failed (Winsock %d)"), WSAGetLastError());
            fechar();
            return TENTAR_DE_NOVO;
        }
        fd_set w, e;
        FD_ZERO(&w);
        FD_ZERO(&e);
        FD_SET(s, &w);
        FD_SET(s, &e);
        timeval prazo = {1, 0};
        rc = select(0, nullptr, &w, &e, &prazo);
        int so = 0, tam = sizeof so;
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&so, &tam);
        if (rc == 0) {
            erro = formatar(tr("no response from %s: are the goggles on USB, with their network set up on the PC?"), host.c_str());
            fechar();
            return TENTAR_DE_NOVO;
        }
        if (FD_ISSET(s, &e) || so != 0) {
            erro = so == WSAECONNREFUSED ? tr(refused)
                                         : formatar(tr("the connection failed (Winsock %d)"), so);
            fechar();
            return TENTAR_DE_NOVO;
        }
        sem_bloquear = 0;
        ioctlsocket(s, FIONBIO, &sem_bloquear);
        BOOL um = TRUE;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&um, sizeof um);
        DWORD prazo_ms = 6000;  // VisorSim waits 6 s for the R
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&prazo_ms, sizeof prazo_ms);
        DWORD prazo_envio_ms = 2000;
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&prazo_envio_ms, sizeof prazo_envio_ms);
        uint8_t c[16];
        cumprimento(c, fps, com_diagnostico);
        if (send(s, (const char*)c, 16, 0) != 16) {
            erro = formatar(tr("the handshake was not sent (Winsock %d)"), WSAGetLastError());
            fechar();
            return TENTAR_DE_NOVO;
        }
        char resposta = 0;
        rc = recv(s, &resposta, 1, 0);
        if (rc <= 0) {
            // i18n: R is the letter the goggles answer the handshake with
            erro = rc == 0 ? tr("the goggles closed the connection before the R")
                 : WSAGetLastError() == WSAETIMEDOUT ? tr("the goggles did not answer the handshake within 6 s")
                                                     : formatar(tr("the answer did not arrive (Winsock %d)"), WSAGetLastError());
            fechar();
            return TENTAR_DE_NOVO;
        }
        if (resposta != 'R') {
            erro = formatar(tr("the answer to the handshake is not in the protocol: 0x%02x"), (unsigned char)resposta);
            fechar();
            return DESISTIR;
        }
        prazo_ms = 0;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&prazo_ms, sizeof prazo_ms);
        {
            std::lock_guard<std::mutex> g(mtx);
            diag = Diagnostico();
            novas.clear();
        }
        leitor = std::thread([this] { ler(); });
        return CONECTADA;
    }

    // The size as uint32 little-endian and the access unit, in a single WSASend, like VisorSim.
    bool mandar(const uint8_t* dados, uint32_t n, bool) override {
        uint32_t cabecalho = n;
        WSABUF partes[2] = {{4, (CHAR*)&cabecalho}, {n, (CHAR*)dados}};
        DWORD enviados = 0;
        if (WSASend(s, partes, n ? 2 : 1, &enviados, 0, nullptr, nullptr) != 0 || enviados != 4 + n) {
            caiu = true;
            return false;
        }
        return true;
    }

private:
    SOCKET s = INVALID_SOCKET;
    std::thread leitor;
    std::mutex mtx;
    Diagnostico diag;
    uint64_t linhas = 0, linhas_estranhas = 0;
    std::vector<std::string> novas;  // the first lines of the connection, not shown yet

    void ler() {
        std::string buf;
        char b[4096];
        for (;;) {
            const int n = recv(s, b, sizeof b, 0);
            if (n <= 0) {
                caiu = true;
                return;
            }
            buf.append(b, n);
            size_t p;
            while ((p = buf.find('\n')) != std::string::npos) {
                std::string l = buf.substr(0, p);
                buf.erase(0, p + 1);
                if (!l.empty() && l.back() == '\r') l.pop_back();
                std::lock_guard<std::mutex> g(mtx);
                linhas++;
                if (!diag.linha(l)) linhas_estranhas++;
                if (linhas <= 4) novas.push_back(l);  // the first ones, raw, to check the format
            }
            if (buf.size() > 65536) buf.clear();
        }
    }
};
