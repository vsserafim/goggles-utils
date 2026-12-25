// tinkerglass.h: the Tinkerglass control link, over the USB of the goggles, without going through the network.
// It is what starts a mod on the goggles and opens a channel to it. This is how VTX talks to PC Display
// (pcdisplay.h), and LiveView, to Screen Cast (screencast.h).
//
// Tinkerglass serves the link on two equal USB interfaces: frames with a short header, with protobuf messages
// on channel 0 and free bytes on the others. Each interface belongs to a single program, and the Tinkerglass
// page in the browser only knows how to use the first one. That is why this starts from the last one, and VTX
// and LiveView share one connection, each on its own channel, with the first one free for the page.
//
// What is spoken here was written from the description of the protocol, without any code from Tinkerglass,
// which is AGPL: contract/tinkerglass-control.proto, which the authors also release under the MIT license. Only
// the messages in use are here.

#pragma once

#include "language.h"
#include "output.h"
#include "version.h"

#include <cfgmgr32.h>
#include <winusb.h>

#include <algorithm>
#include <condition_variable>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#pragma comment(lib, "winusb.lib")
#pragma comment(lib, "cfgmgr32.lib")
#pragma comment(lib, "ws2_32.lib")

namespace tinkerglass {

using Bytes = std::vector<uint8_t>;
using Desistir = std::function<bool()>;  // whether the one waiting no longer wants to

// --- Protobuf, just enough for these messages -----------------------------------------------

struct Escritor {
    Bytes b;

    void varint(uint64_t v) {
        for (; v >= 0x80; v >>= 7) b.push_back((uint8_t)(v | 0x80));
        b.push_back((uint8_t)v);
    }
    // Zero is not written: in proto3, a missing field counts as zero.
    Escritor& numero(uint32_t campo, uint64_t v) {
        if (v) {
            varint((uint64_t)campo << 3);
            varint(v);
        }
        return *this;
    }
    Escritor& dados(uint32_t campo, const void* p, size_t n) {
        varint((uint64_t)campo << 3 | 2);
        varint(n);
        b.insert(b.end(), (const uint8_t*)p, (const uint8_t*)p + n);
        return *this;
    }
    Escritor& texto(uint32_t campo, const std::string& s) { return dados(campo, s.data(), s.size()); }
    Escritor& mensagem(uint32_t campo, const Escritor& m) { return dados(campo, m.b.data(), m.b.size()); }
};

// Walks through the fields of a message. proximo() returns false at the end, and with valido at false if the
// message came cut short.
struct Leitor {
    const uint8_t *p, *fim;
    bool valido = true;
    uint32_t campo = 0;
    uint64_t numero = 0;             // that of the numeric fields
    const uint8_t* dados = nullptr;  // and the contents of the others
    size_t tamanho = 0;

    Leitor(const uint8_t* d, size_t n) : p(d), fim(d + n) {}
    explicit Leitor(const Bytes& b) : Leitor(b.data(), b.size()) {}

    std::string texto() const { return std::string((const char*)dados, tamanho); }
    Leitor dentro() const { return Leitor(dados, tamanho); }

    bool proximo() {
        if (p == fim || !valido) return false;
        uint64_t chave = 0;
        numero = 0;
        dados = p;
        tamanho = 0;
        if (!varint(chave)) return false;
        campo = (uint32_t)(chave >> 3);
        switch (chave & 7) {
            case 0: return varint(numero);
            case 1: return fixo(8);
            case 5: return fixo(4);
            case 2: {
                uint64_t n = 0;
                if (!varint(n)) return false;
                if (n > (uint64_t)(fim - p)) return valido = false;
                dados = p;
                tamanho = (size_t)n;
                p += n;
                return true;
            }
            default: return valido = false;
        }
    }

private:
    bool varint(uint64_t& v) {
        v = 0;
        for (int d = 0; d < 64; d += 7) {
            if (p == fim) return valido = false;
            const uint8_t x = *p++;
            v |= (uint64_t)(x & 0x7f) << d;
            if (!(x & 0x80)) return true;
        }
        return valido = false;
    }
    bool fixo(size_t n) {
        if ((size_t)(fim - p) < n) return valido = false;
        for (size_t i = 0; i < n; i++) numero |= (uint64_t)p[i] << (8 * i);
        p += n;
        return true;
    }
};

// --- The control link -----------------------------------------------------------------------

inline constexpr size_t CABECALHO = 8;
inline constexpr size_t MAIOR_PEDACO = 64 * 1024;  // of a channel, in each frame
inline constexpr uint32_t PROTOCOLO_DO_LINK = 2;   // that of Tinkerglass 0.5; both sides have to speak the same one

inline void por_cabecalho(uint8_t* c, uint8_t canal, uint32_t n) {
    c[0] = 'T';
    c[1] = 1;
    c[2] = canal;
    c[3] = 0;
    for (int i = 0; i < 4; i++) c[4 + i] = (uint8_t)(n >> (8 * i));
}

struct Quadro {
    uint8_t canal = 0;
    Bytes conteudo;
};

// Puts the link frames together from the bytes that arrive, in pieces of any size.
struct SeparadorDeQuadros {
    Bytes b;
    size_t lido = 0;

    void alimentar(const uint8_t* d, size_t n) {
        b.erase(b.begin(), b.begin() + (ptrdiff_t)lido);
        lido = 0;
        b.insert(b.end(), d, d + n);
    }
    bool proximo(Quadro& q) {
        for (;;) {
            const uint8_t* c = b.data() + lido;
            const size_t ha = b.size() - lido;
            // The rest of a frame from whoever used the link before: the next frame starts in another transfer.
            if (ha && (c[0] != 'T' || (ha > 1 && c[1] != 1))) {
                b.clear();
                lido = 0;
                return false;
            }
            if (ha < CABECALHO) return false;
            const uint32_t n = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24;
            if (n > MAIOR_PEDACO) {
                b.clear();
                lido = 0;
                return false;
            }
            if (ha < CABECALHO + n) return false;
            lido += CABECALHO + n;
            if (c[3] != 0) continue;
            q.canal = c[2];
            q.conteudo.assign(c + CABECALHO, c + CABECALHO + n);
            return true;
        }
    }
};

inline Bytes ola() {
    Escritor h;
    h.numero(1, 2).numero(2, PROTOCOLO_DO_LINK).texto(3, "goggles-utils " GOGGLES_UTILS_VERSAO);  // 2: a PC program
    return Escritor().mensagem(1, h).b;
}
inline Bytes pedido(uint32_t id, uint32_t qual, const Escritor& corpo) {
    return Escritor().mensagem(2, Escritor().numero(1, id).mensagem(qual, corpo)).b;
}
inline constexpr uint32_t PEDIDO_INICIAR = 2, PEDIDO_ABRIR_CANAL = 37, PEDIDO_FECHAR_CANAL = 38;

// A mod on the goggles that talks to the PC: what is started, what it receives on opening, and its own name,
// which is not translated and goes without an article.
struct Mod {
    const char *id, *argumento, *nome;
    uint32_t prazo_ms;  // for it to be ready
};
inline Escritor iniciar(const Mod& m) {
    Escritor e;
    e.texto(1, m.id);
    if (*m.argumento) e.texto(2, m.argumento);
    e.numero(3, 1).numero(4, m.prazo_ms);  // the 1: in place of whatever is already open
    return e;
}
inline Escritor abrir_canal(const Mod& m, uint32_t processo) {
    Escritor e;
    e.texto(1, m.id).numero(2, processo);
    return e;
}

struct Resposta {
    enum Codigo : uint32_t { OK = 0, SEM_O_APLICATIVO = 3, SEM_MENU = 4 };
    uint32_t id = 0, codigo = 0, processo = 0, canal = 0;
    std::string texto;
};

// What the goggles send on channel 0, of what matters here.
struct DoLink {
    enum Tipo { OUTRA, BEM_VINDO, RESPOSTA, CANAL_FECHADO, ENCERRANDO };
    Tipo tipo = OUTRA;
    uint32_t protocolo = 0, canal = 0;
    std::string texto;  // the version of Tinkerglass, or the reason
    Resposta resposta;
};

inline DoLink ler_do_link(const Bytes& b) {
    DoLink r;
    for (Leitor m(b); m.proximo();) {
        if (m.campo == 1) {
            r.tipo = DoLink::BEM_VINDO;
            for (Leitor c = m.dentro(); c.proximo();) {
                if (c.campo == 1) r.protocolo = (uint32_t)c.numero;
                if (c.campo == 2) r.texto = c.texto();
            }
        } else if (m.campo == 2) {
            r.tipo = DoLink::RESPOSTA;
            for (Leitor c = m.dentro(); c.proximo();) {
                if (c.campo == 1) r.resposta.id = (uint32_t)c.numero;
                if (c.campo == 2) r.resposta.codigo = (uint32_t)c.numero;
                if (c.campo == 3) r.resposta.texto = c.texto();
                if (c.campo == 4 || c.campo == 20)
                    for (Leitor d = c.dentro(); d.proximo();)
                        if (d.campo == 1) (c.campo == 4 ? r.resposta.processo : r.resposta.canal) = (uint32_t)d.numero;
            }
        } else if (m.campo == 3) {
            for (Leitor e = m.dentro(); e.proximo();) {
                if (e.campo != 3 && e.campo != 7) continue;
                r.tipo = e.campo == 3 ? DoLink::ENCERRANDO : DoLink::CANAL_FECHADO;
                for (Leitor c = e.dentro(); c.proximo();) {
                    if (e.campo == 7 && c.campo == 1) r.canal = (uint32_t)c.numero;
                    if (c.campo == (e.campo == 3 ? 1u : 2u)) r.texto = c.texto();
                }
            }
        }
    }
    return r;
}

// PC Display and Screen Cast send records, each one with its size in front, in four bytes, from the highest to
// the lowest. This puts them together from the bytes of the channel.
struct SeparadorDeRegistros {
    size_t maior;
    Bytes b;

    explicit SeparadorDeRegistros(size_t o_maior) : maior(o_maior) {}

    // Calls ao_registro for each one that was completed. Returns false if what came is not from this protocol.
    template <class F>
    bool alimentar(const Bytes& d, F ao_registro) {
        b.insert(b.end(), d.begin(), d.end());
        size_t i = 0;
        while (b.size() - i >= 4) {
            const size_t n = (size_t)b[i] << 24 | b[i + 1] << 16 | b[i + 2] << 8 | b[i + 3];
            if (!n || n > maior) return false;
            if (b.size() - i < 4 + n) break;
            ao_registro(b.data() + i + 4, n);
            i += 4 + n;
        }
        b.erase(b.begin(), b.begin() + (ptrdiff_t)i);
        return true;
    }
};

// --- The pipe: what the link frames go through ----------------------------------------------

struct Cano {
    virtual ~Cano() = default;
    virtual bool mandar(const Bytes& quadro) = 0;       // one link frame, whole
    virtual int receber(uint8_t* d, size_t n) = 0;      // waits; -1 if it dropped or was interrupted
    virtual void interromper() = 0;                     // from another thread
};

// The simulated goggles of testing/fake_tinkerglass.py, or tinkerglass_link compiled for Linux.
struct CanoTcp : Cano {
    SOCKET s = INVALID_SOCKET;

    ~CanoTcp() override {
        if (s != INVALID_SOCKET) closesocket(s);
    }
    bool abrir(const std::string& host, int porta, std::string& erro) {
        addrinfo dica = {}, *r = nullptr;
        dica.ai_family = AF_INET;
        dica.ai_socktype = SOCK_STREAM;
        if (getaddrinfo(host.c_str(), std::to_string(porta).c_str(), &dica, &r) != 0 || !r) {
            erro = formatar(tr("invalid address: %s"), host.c_str());
            return false;
        }
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        const int rc = connect(s, r->ai_addr, (int)r->ai_addrlen);
        freeaddrinfo(r);
        if (rc != 0) {
            erro = formatar(tr("the connection to %s:%d failed (Winsock %d)"), host.c_str(), porta, WSAGetLastError());
            return false;
        }
        BOOL um = TRUE;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&um, sizeof um);
        DWORD prazo_ms = 2000;
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&prazo_ms, sizeof prazo_ms);
        return true;
    }
    bool mandar(const Bytes& q) override {
        for (size_t i = 0; i < q.size();) {
            const int n = send(s, (const char*)q.data() + i, (int)(q.size() - i), 0);
            if (n <= 0) return false;
            i += (size_t)n;
        }
        return true;
    }
    int receber(uint8_t* d, size_t n) override {
        const int r = recv(s, (char*)d, (int)n, 0);
        return r > 0 ? r : -1;
    }
    void interromper() override { shutdown(s, SD_BOTH); }
};

// {FB3E79DB-1002-4C4B-8308-ED6AE1D27E4A}: the one that Tinkerglass gives to the interfaces of the link, and
// with which Windows puts WinUSB on them by itself.
inline constexpr GUID INTERFACE_DO_LINK = {0xfb3e79db, 0x1002, 0x4c4b, {0x83, 0x08, 0xed, 0x6a, 0xe1, 0xd2, 0x7e, 0x4a}};

// The links of the goggles that are on USB, from the last to the first: the interface number is at the end of the path.
inline std::vector<std::wstring> links() {
    std::vector<std::wstring> r;
    GUID g = INTERFACE_DO_LINK;
    ULONG n = 0;
    if (CM_Get_Device_Interface_List_SizeW(&n, &g, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || n < 2) return r;
    std::vector<wchar_t> nomes(n + 1);
    if (CM_Get_Device_Interface_ListW(&g, nullptr, nomes.data(), n, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) return r;
    for (const wchar_t* p = nomes.data(); *p; p += wcslen(p) + 1) r.push_back(p);
    std::sort(r.rbegin(), r.rend());
    return r;
}

struct CanoUsb : Cano {
    HANDLE aparelho = INVALID_HANDLE_VALUE, parar = nullptr, feito[2] = {};  // for sending and for receiving
    WINUSB_INTERFACE_HANDLE usb = nullptr;
    uint8_t ida = 0, volta = 0;

    ~CanoUsb() override {
        if (usb) WinUsb_Free(usb);
        if (aparelho != INVALID_HANDLE_VALUE) CloseHandle(aparelho);
        for (HANDLE h : {parar, feito[0], feito[1]})
            if (h) CloseHandle(h);
    }

    // Returns 0, or the Windows error: ERROR_ACCESS_DENIED if another program has the link.
    DWORD abrir(const std::wstring& caminho) {
        aparelho = CreateFileW(caminho.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                               FILE_FLAG_OVERLAPPED, nullptr);
        if (aparelho == INVALID_HANDLE_VALUE || !WinUsb_Initialize(aparelho, &usb)) return GetLastError();
        USB_INTERFACE_DESCRIPTOR d = {};
        if (!WinUsb_QueryInterfaceSettings(usb, 0, &d)) return GetLastError();
        for (UCHAR i = 0; i < d.bNumEndpoints; i++) {
            WINUSB_PIPE_INFORMATION p = {};
            if (!WinUsb_QueryPipe(usb, 0, i, &p) || p.PipeType != UsbdPipeTypeBulk) continue;
            (USB_ENDPOINT_DIRECTION_IN(p.PipeId) ? volta : ida) = p.PipeId;
        }
        if (!ida || !volta) return ERROR_NOT_SUPPORTED;
        // A frame is a transfer: if it fills the last packet, an empty one says that it is over.
        UCHAR sim = 1;
        if (!WinUsb_SetPipePolicy(usb, ida, SHORT_PACKET_TERMINATE, sizeof sim, &sim)) return GetLastError();
        parar = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        for (HANDLE& h : feito) h = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        return 0;
    }

    bool mandar(const Bytes& q) override {
        OVERLAPPED o = {};
        o.hEvent = feito[0];
        ResetEvent(o.hEvent);
        if (!WinUsb_WritePipe(usb, ida, (PUCHAR)q.data(), (ULONG)q.size(), nullptr, &o) && GetLastError() != ERROR_IO_PENDING) return false;
        ULONG n = 0;
        return esperar(o, 2000, n) && n == q.size();
    }
    int receber(uint8_t* d, size_t n) override {
        for (;;) {
            OVERLAPPED o = {};
            o.hEvent = feito[1];
            ResetEvent(o.hEvent);
            if (!WinUsb_ReadPipe(usb, volta, d, (ULONG)n, nullptr, &o) && GetLastError() != ERROR_IO_PENDING) return -1;
            ULONG veio = 0;
            if (!esperar(o, INFINITE, veio)) return -1;
            if (veio) return (int)veio;  // the empty packet only closes the previous transfer
        }
    }
    void interromper() override { SetEvent(parar); }

private:
    // If the deadline passed or it was interrupted, it cancels, and only returns after Windows lets go of the memory.
    bool esperar(OVERLAPPED& o, DWORD prazo_ms, ULONG& n) {
        const HANDLE dois[] = {o.hEvent, parar};
        const bool cancelar = WaitForMultipleObjects(2, dois, FALSE, prazo_ms) != WAIT_OBJECT_0;
        if (cancelar) CancelIoEx(aparelho, &o);
        return WinUsb_GetOverlappedResult(usb, &o, &n, TRUE) && !cancelar;
    }
};

// --- The connection -------------------------------------------------------------------------

// Whoever uses a channel. It is called with the connection locked, from the thread that reads the link for
// everyone: it must not take long, nor call the connection back.
struct Ouvinte {
    virtual void chegou(const Bytes& pedaco) = 0;
    // The channel is over, and with it what this listener had. If it was the whole connection that dropped, caiu is true.
    virtual void acabou(bool caiu, const std::string& motivo) = 0;

protected:
    ~Ouvinte() = default;
};

class Link {
public:
    // The connection to these goggles that is already open, or a new one. It closes when the last one lets go
    // of it. Without host, over USB; with it, over TCP, for the tests.
    static Resultado abrir(const std::string& host, int porta, const Desistir& desistir, std::shared_ptr<Link>& link, std::string& erro) {
        static std::mutex um_por_vez;
        static std::map<std::string, std::weak_ptr<Link>> abertos;
        std::lock_guard<std::mutex> g(um_por_vez);
        std::weak_ptr<Link>& aberto = abertos[host.empty() ? "" : host + ":" + std::to_string(porta)];
        link = aberto.lock();
        if (link && !link->caiu) return CONECTADA;
        link.reset(new Link());
        const Resultado r = link->conectar(host, porta, desistir, erro);
        if (r == CONECTADA)
            aberto = link;
        else
            link.reset();
        return r;
    }

    ~Link() {
        if (cano) cano->interromper();
        if (leitor.joinable()) leitor.join();
    }

    const std::string& versao() const { return versao_; }  // that of Tinkerglass

    // Starts the mod on the goggles and opens a channel to it. From then on, what comes belongs to the
    // listener, until it is let go with largar.
    Resultado abrir_canal(const Mod& mod, Ouvinte& quem, const Desistir& desistir, std::string& erro) {
        // It is only worth trying again if it was the connection that dropped: each attempt opens the mod on the goggles.
        auto falhou = [&](const std::string& o_que) {
            std::lock_guard<std::mutex> g(mtx);
            erro = motivo.empty() ? o_que : formatar(tr("%s: %s"), o_que.c_str(), motivo.c_str());  // i18n: what went wrong, and why
            return caiu ? TENTAR_DE_NOVO : DESISTIR;
        };
        auto r = pedir(PEDIDO_INICIAR, iniciar(mod), nullptr, desistir);
        if (!r) return falhou(formatar(tr("%s did not open on the goggles"), mod.nome));
        if (r->codigo == Resposta::SEM_O_APLICATIVO) {
            erro = formatar(tr("the goggles do not have %s: install it from the Tinkerglass page"), mod.nome);
            return DESISTIR;
        }
        if (r->codigo == Resposta::SEM_MENU) {
            erro = tr("Tinkerglass has not finished starting on the goggles yet");
            return TENTAR_DE_NOVO;
        }
        if (r->codigo != Resposta::OK) return falhou(formatar(tr("%s did not open on the goggles: %s"), mod.nome, r->texto.c_str()));
        r = pedir(PEDIDO_ABRIR_CANAL, tinkerglass::abrir_canal(mod, r->processo), &quem, desistir);
        if (!r) return falhou(formatar(tr("the channel to %s did not open"), mod.nome));
        if (r->codigo != Resposta::OK || !r->canal) return falhou(formatar(tr("the channel to %s did not open: %s"), mod.nome, r->texto.c_str()));
        return CONECTADA;
    }

    // Over the listener's channel. Returns false if it is already over.
    bool mandar(const Ouvinte& quem, const Bytes& dados) {
        for (size_t i = 0; i < dados.size(); i += MAIOR_PEDACO) {
            const uint8_t canal = canal_de(quem);
            if (!canal || !mandar_quadro(canal, dados.data() + i, std::min(MAIOR_PEDACO, dados.size() - i))) return false;
        }
        return true;
    }

    // Closes the channel, if it is not over yet. On return, nobody calls the listener anymore.
    void largar(const Ouvinte& quem) {
        uint8_t canal = canal_de(quem);
        uint32_t id = 0;
        {
            std::lock_guard<std::mutex> g(mtx);
            if (!canais.erase(canal)) return;
            id = ++ultimo_pedido;
        }
        fechar_canal(id, canal);
    }

private:
    struct Pedido {
        Ouvinte* quem = nullptr;  // who gets the channel that it opens
        std::optional<Resposta> resposta;
    };

    // The goggles serve one request at a time, and starting a mod can take 30 s.
    static constexpr double PRAZO_DE_UM_PEDIDO_S = 40;

    std::unique_ptr<Cano> cano;
    std::thread leitor;
    std::mutex mtx, mtx_cano;  // the second one, so that a link frame does not get into the middle of another
    std::condition_variable mudou;
    std::atomic<bool> caiu{false};
    std::string motivo, versao_;
    std::optional<uint32_t> protocolo;
    uint32_t ultimo_pedido = 0;
    std::map<uint32_t, Pedido> pedidos;
    std::map<uint8_t, Ouvinte*> canais;

    Link() = default;

    Resultado conectar(const std::string& host, int porta, const Desistir& desistir, std::string& erro) {
        if (!abrir_cano(host, porta, erro)) return TENTAR_DE_NOVO;
        leitor = std::thread([this] { ler(); });
        mandar_no_link(ola());
        std::unique_lock<std::mutex> g(mtx);
        for (const double ate = agora() + 3; !protocolo && !caiu && agora() < ate && !desistir();) mudou.wait_for(g, std::chrono::milliseconds(50));
        if (!protocolo) {
            erro = tr("Tinkerglass did not respond: is it running on the goggles?");
            return TENTAR_DE_NOVO;
        }
        if (*protocolo != PROTOCOLO_DO_LINK) {
            erro = formatar(tr("Tinkerglass %s on the goggles speaks protocol %u, and Goggles Utils speaks %u: update %s"), versao_.c_str(),
                            *protocolo, PROTOCOLO_DO_LINK, *protocolo < PROTOCOLO_DO_LINK ? "Tinkerglass" : "Goggles Utils");
            return DESISTIR;
        }
        return CONECTADA;
    }

    bool abrir_cano(const std::string& host, int porta, std::string& erro) {
        if (!host.empty()) {
            auto c = std::make_unique<CanoTcp>();
            if (!c->abrir(host, porta, erro)) return false;
            cano = std::move(c);
            return true;
        }
        const std::vector<std::wstring> todos = links();
        DWORD falha = 0;
        for (const std::wstring& caminho : todos) {
            auto c = std::make_unique<CanoUsb>();
            falha = c->abrir(caminho);
            if (!falha) {
                cano = std::move(c);
                return true;
            }
        }
        erro = todos.empty() ? tr("no goggles with Tinkerglass found on USB: are they on, plugged in, and past the startup screen?")
               : falha == ERROR_ACCESS_DENIED
                   ? tr("another program is using the goggles: close the Tinkerglass page in the browser, or eyepiece-pc")
                   : formatar(tr("the Tinkerglass USB link did not open (Windows error %lu)"), falha);
        return false;
    }

    void cair(const std::string& por_que) {
        {
            std::lock_guard<std::mutex> g(mtx);
            if (caiu) return;
            motivo = por_que;
            caiu = true;
            for (auto& c : canais) c.second->acabou(true, motivo);
            canais.clear();
        }
        mudou.notify_all();
    }

    bool mandar_quadro(uint8_t qual, const uint8_t* d, size_t n) {
        Bytes q(CABECALHO + n);
        por_cabecalho(q.data(), qual, (uint32_t)n);
        if (n) memcpy(q.data() + CABECALHO, d, n);
        {
            std::lock_guard<std::mutex> g(mtx_cano);
            if (caiu) return false;
            if (cano->mandar(q)) return true;
        }
        cair(tr("the goggles did not receive what was sent"));
        return false;
    }
    bool mandar_no_link(const Bytes& m) { return mandar_quadro(0, m.data(), m.size()); }
    void fechar_canal(uint32_t id, uint8_t canal) { mandar_no_link(pedido(id, PEDIDO_FECHAR_CANAL, Escritor().numero(1, canal))); }

    uint8_t canal_de(const Ouvinte& quem) {
        std::lock_guard<std::mutex> g(mtx);
        for (const auto& c : canais)
            if (c.second == &quem) return c.first;
        return 0;
    }

    // Empty if the connection dropped, if the caller gave up or if the answer did not come, and then the
    // connection is no good anymore.
    std::optional<Resposta> pedir(uint32_t qual, const Escritor& corpo, Ouvinte* quem, const Desistir& desistir) {
        uint32_t id = 0;
        {
            std::lock_guard<std::mutex> g(mtx);
            id = ++ultimo_pedido;
            pedidos[id].quem = quem;
        }
        mandar_no_link(pedido(id, qual, corpo));
        std::optional<Resposta> r;
        bool venceu = false;
        {
            std::unique_lock<std::mutex> g(mtx);
            const Pedido& p = pedidos[id];
            for (const double ate = agora() + PRAZO_DE_UM_PEDIDO_S; !p.resposta && !caiu && !venceu && !desistir(); venceu = agora() >= ate)
                mudou.wait_for(g, std::chrono::milliseconds(50));
            r = p.resposta;
            pedidos.erase(id);
        }
        if (venceu && !r) cair(tr("Tinkerglass stopped responding"));
        return r;
    }

    void ler() {
        Bytes b(2 * MAIOR_PEDACO);  // a transfer is a frame, and fits whole
        SeparadorDeQuadros quadros;
        for (;;) {
            const int n = cano->receber(b.data(), b.size());
            if (n < 0) return cair(tr("the goggles are no longer on USB, or Tinkerglass stopped"));
            quadros.alimentar(b.data(), (size_t)n);
            for (Quadro q; quadros.proximo(q);) {
                if (q.canal == 0) {
                    ao_link(ler_do_link(q.conteudo));
                    continue;
                }
                std::lock_guard<std::mutex> g(mtx);
                const auto c = canais.find(q.canal);
                if (c != canais.end()) c->second->chegou(q.conteudo);
            }
        }
    }

    void ao_link(const DoLink& m) {
        if (m.tipo == DoLink::ENCERRANDO) return cair(formatar(tr("Tinkerglass closed the connection: %s"), m.texto.c_str()));
        uint32_t fechar = 0;
        {
            std::lock_guard<std::mutex> g(mtx);
            if (m.tipo == DoLink::BEM_VINDO) {
                protocolo = m.protocolo;
                versao_ = m.texto;
            } else if (m.tipo == DoLink::CANAL_FECHADO) {
                const auto c = canais.find((uint8_t)m.canal);
                if (c != canais.end()) {
                    c->second->acabou(false, m.texto);
                    canais.erase(c);
                }
            } else if (m.tipo == DoLink::RESPOSTA) {
                const auto p = pedidos.find(m.resposta.id);
                if (p != pedidos.end()) {
                    // Right now: what the channel brings comes right behind.
                    if (m.resposta.canal && p->second.quem) canais[(uint8_t)m.resposta.canal] = p->second.quem;
                    p->second.resposta = m.resposta;
                } else if (m.resposta.canal) {
                    fechar = ++ultimo_pedido;  // they gave up on it before it opened
                }
            }
        }
        mudou.notify_all();
        if (fechar) fechar_canal(fechar, (uint8_t)m.resposta.canal);
    }
};

}  // namespace tinkerglass
