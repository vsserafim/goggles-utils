// page_liveview.cpp: the page that shows and records what the goggles show, coming from Tinkerglass Screen Cast or from
// DJI LiveView. Connecting starts a session that waits for whatever is missing, the cable, the network or the video, and
// restores itself; while there is no picture, its place says what is missing and how to prepare the goggles. The recording
// takes the video as it came, and ends whole even on disconnecting or closing the app midway. The engine is liveview.h.

#include "window.h"
#include "liveview.h"
#include "video_view.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace pagina_liveview {

using namespace janela;
using liveview::Evento;
using liveview::Gravado;
using liveview::Medidas;
using liveview::Origem;
using liveview::Sessao;

const wchar_t* CLASSE = L"goggles-utils.liveview";
const wchar_t* CLASSE_TELA = L"goggles-utils.video";
const wchar_t* MANUAL = L"https://dl.djicdn.com/downloads/DJI_Goggles_3/DJI_Goggles_3_User_Manual_EN.pdf";
// In English: por_aviso translates them.
const std::vector<TelaVideo::Passo> PASSOS_DO_TINKERGLASS = {
    {N_(L"Connect the goggles to the PC"), N_(L"With the goggles on, and a USB-C cable that carries data.")},
    {N_(L"Install Screen Cast on them"),
     N_(L"It is a Tinkerglass mod, installed from the Tinkerglass page in the browser. It opens by itself when you connect.")},
    {N_(L"Without Tinkerglass, change the source"),
     N_(L"With the DJI source, the video comes over the goggles USB network, and the goggles are set up another way.")},
};
const std::vector<TelaVideo::Passo> PASSOS_DA_DJI = {
    {N_(L"Connect the goggles to the PC"), N_(L"With the goggles on, and a USB-C cable that carries data.")},
    // i18n: the menu names stay in English, as the goggles show them
    {N_(L"Turn on the wired OTG connection"), N_(L"On the goggles, in Settings > About, turn on OTG Wired Connection.")},
    {N_(L"Share LiveView"),  // i18n: the menu names stay in English, as the goggles show them
     N_(L"Push the 5D button back and turn on Share Liveview to Mobile Device via Wi-Fi. The video comes over the cable, but only "
        L"with it on.")},
    // i18n: the menu names stay in English, as the goggles show them
    {N_(L"Without the drone, show the screen anyway"), N_(L"In Settings > Camera > Advanced Camera Settings, turn on Camera View Recording.")},
};

enum : int { ID_MANUAL = 200, ID_CHEIA, ID_GRAVACOES, ID_GRAVAR, ID_CONECTAR, ID_FONTE };
constexpr UINT WM_APP_EVENTO = WM_APP + 1, WM_APP_MEDIDAS = WM_APP + 2, WM_APP_IMAGEM = WM_APP + 3, WM_APP_GRAVADO = WM_APP + 4,
               WM_APP_PAROU = WM_APP + 5;
constexpr UINT_PTR TIMER_SITUACAO = 1, TIMER_PONTEIRO = 2;
constexpr int ALTURA_DA_FONTE = 52;

enum class Situacao { DESLIGADO, LIGADO, PARANDO };
enum class Gravacao { NENHUMA, ANDANDO, SALVANDO };

struct {
    HWND pagina = nullptr, tela = nullptr, r_fonte = nullptr, fonte = nullptr, manual = nullptr, cheia = nullptr, gravacoes = nullptr, gravar = nullptr, conectar = nullptr;
    Faixa faixa;
    TelaVideo video;
    std::unique_ptr<Sessao> sessao;
    std::thread motor, salvador;
    Situacao situacao = Situacao::DESLIGADO;
    Gravacao gravacao = Gravacao::NENHUMA;
    Evento ultimo = Evento::INFO;  // the last thing the session told
    std::string motivo;
    bool com_imagem = false;                    // there is a picture, and it is moving
    std::atomic<bool> avisar_imagem{false};     // the next picture is the first one, or the first one after a stop
    int sem_decodificar = 0;                    // seconds with video arriving and no picture
    bool pediu_rede = false;                    // once per connection: whoever declined is not asked again
    double gravando_desde = 0;
    Origem origem;                              // the chosen one, or the test one
    POINT ponteiro = {-1, -1};
    double ponteiro_parado = 0;
} g;

bool ligado() { return g.situacao != Situacao::DESLIGADO; }
bool usando_rede() { return ligado() && g.origem.na_rede_usb(); }
HWND botao_principal() { return g.conectar; }

// --- What is shown --------------------------------------------------------------------------

void por_aviso(const std::wstring& titulo, const std::wstring& texto, bool com_passos) {
    TelaVideo::Aviso a = {titulo, texto, {}};
    if (com_passos)
        for (const TelaVideo::Passo& p : g.origem.tipo == Origem::DJI ? PASSOS_DA_DJI : PASSOS_DO_TINKERGLASS)
            a.passos.push_back({tr(p.titulo.c_str()), tr(p.texto.c_str())});
    g.video.avisar(a);
    escrever(g.tela, a.corrido());
}

// The situation in words, on the strip and in the place of the picture. Over the DJI network, without the goggles on
// USB, or without their network, that is what is said, and not that the session did not open.
void mostrar_situacao() {
    if (g.situacao == Situacao::DESLIGADO) {
        por_aviso(tr(L"See on your PC what the goggles show"), tr(L"Set them up like this and click Connect."), true);
        return;
    }
    if (g.com_imagem) {
        g.video.sem_aviso();
        escrever(g.tela, tr(L"Live video from the goggles"));
        g.faixa.mostrar(Tom::BOM, tr(L"Live"));
        const bool gravando = g.gravacao == Gravacao::ANDANDO;
        // i18n: what is going on, shown on the LiveView tab after its name: keep it short
        atividade(Area::LIVEVIEW, gravando ? tr_c(L"activity", L"recording") : tr_c(L"activity", L"live"), gravando ? Tom::RUIM : Tom::BOM);
        return;
    }
    Tom tom = Tom::ESPERA;
    std::wstring titulo = tr(L"Looking for the goggles"), texto = capitalizar(larga(g.motivo));
    bool passos = true;
    const RedeUsb& r = rede();
    const bool no_cabo = g.origem.na_rede_usb(), dji = g.origem.tipo == Origem::DJI;
    if (g.ultimo == Evento::AO_VIVO) {
        titulo = tr(L"Receiving the video");
        texto = tr(L"The picture is on its way.");
        if (g.sem_decodificar >= 3) {
            titulo = tr(L"The video arrives, but no picture gets decoded");
            texto = dji ? tr(L"On the goggles, turn LiveView sharing off and on again.") : tr(L"Disconnect and connect again.");
        }
        passos = false;
    } else if (g.ultimo == Evento::PAROU) {
        titulo = tr(L"The video stopped");
        if (dji) texto = tr(L"Asking the goggles for it again…");
        passos = false;
    } else if (no_cabo && mudando_rede()) {
        titulo = tr(L"Allow Windows to set up the goggles network");
        texto = tr(L"The PC gets the address 192.168.60.1/30 on their cable. The rest of the network does not change.");
        passos = false;
    } else if (no_cabo && r.estado == RedeUsb::SEM_OCULOS) {
        titulo = tr(L"Waiting for the goggles on USB");
        texto = tr(L"The PC does not see them yet. Check the cable, and that they are on.");
    } else if (no_cabo && r.estado == RedeUsb::SEM_REDE) {
        titulo = tr(L"The goggles are on USB, without a network");
        texto = larga(r.motivo);
    } else if (no_cabo && r.estado == RedeUsb::CONFLITO) {
        tom = Tom::RUIM;
        titulo = tr(L"The goggles network has a conflict");
        texto = tr(L"The reason is at the bottom of the window.");
        passos = false;
    } else if (no_cabo && r.estado == RedeUsb::A_CONFIGURAR) {
        titulo = tr(L"The goggles network is not set up yet");
        texto = tr(L"Click Set up the network, at the bottom, and allow Windows to do it.");
        passos = false;
    } else if (g.ultimo == Evento::SEM_VIDEO) {
        titulo = tr(L"The goggles answered, but no video is coming");
        if (dji) texto = tr(L"Turn on LiveView sharing on them. If it was already on, turn it off and on again.");
        passos = dji;
    }
    por_aviso(titulo, texto, passos);
    g.faixa.mostrar(tom, titulo);
    atividade(Area::LIVEVIEW, tr_c(L"activity", L"waiting for the goggles"), tom);  // i18n: shown on the LiveView tab, after its name: keep it short
}

// The buttons grow with the text, from right to left.
void dispor_faixa() {
    if (em_tela_cheia()) return;
    RECT r;
    GetClientRect(g.pagina, &r);
    const int l = sem_escala(r.right), topo = sem_escala(r.bottom) - Faixa::ALTURA;
    const int l_conectar = largura_do_botao(g.conectar, 160), l_gravar = largura_do_botao(g.gravar, 150),
              l_pilha = largura_do_botao(g.manual, largura_do_botao(g.cheia, largura_do_botao(g.gravacoes, 130)));
    const int conectar = l - 16 - l_conectar, gravar = conectar - 12 - l_gravar, pilha = gravar - 12 - l_pilha;
    por(g.conectar, conectar, topo + 24, l_conectar, 48);
    por(g.gravar, gravar, topo + 24, l_gravar, 48);
    por(g.manual, pilha, topo + 15, l_pilha, 30);
    por(g.cheia, pilha, topo + 15, l_pilha, 30);
    por(g.gravacoes, pilha, topo + 51, l_pilha, 30);
    g.faixa.dispor(topo, pilha);
}

void mostrar_botoes() {
    const bool desligado = g.situacao == Situacao::DESLIGADO, normal = !em_tela_cheia();
    // i18n: shown on a button, keep it short
    escrever(g.conectar, desligado ? tr(L"Connect") : g.situacao == Situacao::LIGADO ? tr(L"Disconnect") : tr(L"Disconnecting…"));
    habilitar(g.conectar, g.situacao != Situacao::PARANDO);
    // i18n: shown on a button, keep it short
    escrever(g.gravar, g.gravacao == Gravacao::NENHUMA ? tr(L"Record") : g.gravacao == Gravacao::ANDANDO ? tr(L"Stop recording") : tr(L"Saving…"));
    dispor_faixa();
    // With the video stopped, the recording in progress can still be ended; a new one waits for the picture.
    habilitar(g.gravar, g.situacao == Situacao::LIGADO && (g.gravacao == Gravacao::ANDANDO || (g.gravacao == Gravacao::NENHUMA && g.com_imagem)));
    const HWND foco = GetFocus();
    if (desligado ? foco == g.cheia : foco == g.manual || foco == g.fonte) SetFocus(g.conectar);
    ShowWindow(g.manual, desligado && normal ? SW_SHOWNA : SW_HIDE);
    ShowWindow(g.cheia, !desligado && normal ? SW_SHOWNA : SW_HIDE);
}

// The choice of source is at the top, and disappears with the session on, so that the video gets the full height.
void dispor_tela() {
    RECT r;
    GetClientRect(g.pagina, &r);
    const bool cheia = em_tela_cheia(), escolher = !ligado() && !cheia;
    const int topo = escolher ? S(ALTURA_DA_FONTE) : 0;
    SetWindowPos(g.tela, nullptr, 0, topo, r.right, std::max(0L, r.bottom - topo - (cheia ? 0 : S(Faixa::ALTURA))), SWP_NOZORDER | SWP_NOACTIVATE);
    for (HWND h : {g.r_fonte, g.fonte}) ShowWindow(h, escolher ? SW_SHOWNA : SW_HIDE);
}

// The PC screen does not turn off while there is video to see.
void manter_tela_acesa(bool sim) { SetThreadExecutionState(ES_CONTINUOUS | (sim ? ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : 0)); }

void por_imagem(bool sim) {
    g.com_imagem = sim;
    g.sem_decodificar = 0;
    g.avisar_imagem = !sim;
    manter_tela_acesa(sim);
    if (!sim) escrever(g.faixa.medidas, L"");
    mostrar_situacao();
    mostrar_botoes();
}

// --- Recording ------------------------------------------------------------------------------

std::wstring so_o_nome(const std::string& caminho) {
    const std::wstring c = larga(caminho);
    return c.substr(c.find_last_of(L'\\') + 1);
}

void gravar() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    const std::wstring arquivo = pasta_dos_videos() + larga(formatar("\\Goggles %04d-%02d-%02d %02d.%02d.%02d.mp4", t.wYear, t.wMonth,
                                                                        t.wDay, t.wHour, t.wMinute, t.wSecond));
    std::string erro;
    if (!g.sessao->gravar(utf8(arquivo), erro)) {
        registrar("liveview", formatar(tr("recording: %s"), erro.c_str()));
        escrever(g.faixa.detalhe, larga(formatar(tr("Not recorded: %s"), erro.c_str())), Tom::RUIM);
        return;
    }
    registrar("liveview", formatar(tr("recording to %s"), utf8(arquivo).c_str()));
    g.gravacao = Gravacao::ANDANDO;
    g.gravando_desde = agora();
    escrever(g.faixa.detalhe, tr_c(L"activity", L"Recording"), Tom::NORMAL);
    mostrar_situacao();
    mostrar_botoes();
}

// Saving waits for ffmpeg to finish the file, off the window thread.
void parar_gravacao() {
    if (g.salvador.joinable()) g.salvador.join();
    g.gravacao = Gravacao::SALVANDO;
    Sessao* s = g.sessao.get();
    g.salvador = std::thread([s] { s->parar_gravacao(); });
    mostrar_situacao();
    mostrar_botoes();
}

void ao_gravar(const Gravado& r) {
    g.gravacao = Gravacao::NENHUMA;
    // i18n: the folder, with the name Windows shows for it in your language
    const std::string pasta = std::string(tr("Videos")) + "\\Goggles Utils", nome = utf8(so_o_nome(r.caminho));
    if (!r.erro.empty())
        escrever(g.faixa.detalhe, larga(formatar(tr("Recording with an error: %s"), r.erro.c_str())), Tom::RUIM);
    else if (r.perdidas)
        // i18n: the first %s is a folder, and the second, a file
        escrever(g.faixa.detalhe, larga(formatar(tr_n("Recorded in %s: %s (the disk could not keep up with %llu frame)",
                                                      "Recorded in %s: %s (the disk could not keep up with %llu frames)", r.perdidas),
                                                 pasta.c_str(), nome.c_str(), (unsigned long long)r.perdidas)),
                 Tom::ESPERA);
    else
        // i18n: the first %s is a folder, and the second, a file
        escrever(g.faixa.detalhe, larga(formatar(tr("Recorded in %s: %s"), pasta.c_str(), nome.c_str())), Tom::BOM);
    mostrar_situacao();
    mostrar_botoes();
}

// --- The session ----------------------------------------------------------------------------

// The missing network is requested from Windows by itself, once, when the goggles show up.
void pedir_rede() {
    if (g.situacao != Situacao::LIGADO || !g.origem.na_rede_usb() || g.pediu_rede || !rede().pode_configurar()) return;
    g.pediu_rede = true;
    configurar_rede();
}

void conectar() {
    if (g.situacao != Situacao::DESLIGADO) return;
    auto s = std::make_unique<Sessao>();
    s->o.origem = g.origem;
    const HWND h = g.pagina;
    s->avisar = [h](Evento e, const std::string& t) {
        registrar("liveview", t);
        PostMessageW(h, WM_APP_EVENTO, (WPARAM)e, (LPARAM) new std::string(t));
    };
    s->medir = [h](const Medidas& m) { PostMessageW(h, WM_APP_MEDIDAS, 0, (LPARAM) new Medidas(m)); };
    s->imagem = [h](liveview::Bytes& b) {
        g.video.imagem(b);
        if (g.avisar_imagem.exchange(false)) PostMessageW(h, WM_APP_IMAGEM, 0, 0);
    };
    s->ao_gravar = [h](const Gravado& r) {  // when the app closes, the message does not arrive, and the log entry does
        registrar("liveview", formatar(r.erro.empty() ? tr("recording: %llu units, %llu lost") : tr("recording: %llu units, %llu lost, %s"),
                                       (unsigned long long)r.unidades, (unsigned long long)r.perdidas, r.erro.c_str()));
        PostMessageW(h, WM_APP_GRAVADO, 0, (LPARAM) new Gravado(r));
    };
    Sessao* p = s.get();
    g.sessao = std::move(s);
    g.situacao = Situacao::LIGADO;
    g.ultimo = Evento::PROCURANDO;
    g.motivo.clear();
    g.pediu_rede = false;
    registrar("liveview", formatar(tr("connecting to %s"), g.origem.nome()));
    g.motor = std::thread([p, h] { PostMessageW(h, WM_APP_PAROU, (WPARAM)p->rodar(), 0); });
    escrever(g.faixa.detalhe, L"", Tom::SUAVE);
    SetTimer(h, TIMER_SITUACAO, 1000, nullptr);
    pedir_rede();
    por_imagem(false);
    dispor_tela();
}

void desconectar() {
    if (g.situacao != Situacao::LIGADO) return;
    g.sessao->parar = true;
    g.situacao = Situacao::PARANDO;
    if (g.gravacao == Gravacao::ANDANDO) g.gravacao = Gravacao::SALVANDO;  // the session saves it before leaving
    mostrar_botoes();
}

void ao_parar() {
    g.motor.join();
    if (g.salvador.joinable()) g.salvador.join();
    g.sessao.reset();
    g.situacao = Situacao::DESLIGADO;
    KillTimer(g.pagina, TIMER_SITUACAO);
    const bool erro = g.ultimo == Evento::ERRO;
    por_imagem(false);
    dispor_tela();
    g.video.sem_imagem();
    atividade(Area::LIVEVIEW, L"", Tom::SUAVE);
    if (erro)
        g.faixa.mostrar(Tom::RUIM, capitalizar(larga(g.motivo)));
    else
        g.faixa.mostrar(Tom::NORMAL, tr(L"Disconnected"));
}

void ao_medir(const Medidas& m) {
    if (g.situacao != Situacao::LIGADO) return;
    if (((int)m.t) % 10 == 0 && m.unidades > 0)
        // i18n: a technical log line; a unit is one piece of the video stream
        registrar("liveview", formatar(tr("%.1f units/s, %.1f Mb/s, %.1f pictures/s, %d × %d, %llu lost, %llu left out of the decoder"),
                                       m.unidades, m.mbps, m.imagens, m.tamanho.largura, m.tamanho.altura,
                                       (unsigned long long)m.perdidas, (unsigned long long)m.atrasadas));
    if (m.tamanho.altura) g.video.proporcao((double)m.tamanho.largura / m.tamanho.altura);
    if (!g.com_imagem) {
        g.sem_decodificar = m.unidades > 0 ? g.sem_decodificar + 1 : 0;
        return;
    }
    std::wstring t = larga(formatar(tr("%s fps · %s Mb/s"), utf8(numero(m.imagens, 0)).c_str(), utf8(numero(m.mbps, 1)).c_str()));
    if (m.tamanho.altura) t += SEPARADOR + tamanho(m.tamanho.largura, m.tamanho.altura);
    // i18n: in the stats line: pieces of the video lost on the way
    if (m.perdidas) t += SEPARADOR + larga(formatar(tr_n("%llu lost", "%llu lost", m.perdidas), (unsigned long long)m.perdidas));
    // i18n: in the stats line: pieces of the video that came faster than they could be decoded
    if (m.atrasadas) t += SEPARADOR + larga(formatar(tr_n("%llu late", "%llu late", m.atrasadas), (unsigned long long)m.atrasadas));
    escrever(g.faixa.medidas, t);
}

void atender(const Pedido& p) {
    if (!p.fonte_liveview.empty() && g.situacao == Situacao::DESLIGADO) {
        if (!g.origem.ler(p.fonte_liveview)) {
            g.faixa.mostrar(Tom::RUIM, larga(formatar(tr("The LiveView source is tinkerglass or dji, not %s"), p.fonte_liveview.c_str())));
            return;  // without connecting the other one in its place
        }
        ComboBox_SetCurSel(g.fonte, g.origem.tipo);
        mostrar_situacao();
    }
    if (p.conectar) conectar();
}

void ao_mudar_rede(const std::string&) {
    if (g.situacao == Situacao::LIGADO) mostrar_situacao();
}

void alternar_tela_cheia() { tela_cheia(!em_tela_cheia()); }

void ao_mudar_tema() {
    const Cores& c = cores();
    g.video.paleta({c.fundo, c.texto, c.suave, alto_contraste() ? c.texto : c.destaque});
    g.video.dpi(dpi());
}

void encerrar() {
    if (g.sessao) g.sessao->parar = true;
    if (g.motor.joinable()) g.motor.join();
    if (g.salvador.joinable()) g.salvador.join();
    g.sessao.reset();
    g.video.fechar();
    manter_tela_acesa(false);
}

// --- The windows ----------------------------------------------------------------------------

// In full screen, the pointer disappears after two seconds without moving.
void conferir_ponteiro() {
    POINT p;
    GetCursorPos(&p);
    if (p.x != g.ponteiro.x || p.y != g.ponteiro.y) {
        g.ponteiro = p;
        g.ponteiro_parado = agora();
    } else if (em_tela_cheia() && agora() - g.ponteiro_parado > 2 && GetForegroundWindow() == principal() && WindowFromPoint(p) == g.tela) {
        SetCursor(nullptr);
    }
}

LRESULT CALLBACK tela(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: ValidateRect(h, nullptr); g.video.redesenhar(); return 0;
        case WM_SIZE: g.video.redesenhar(); return 0;
        case WM_LBUTTONDBLCLK: alternar_tela_cheia(); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

void dispor() {
    const bool cheia = em_tela_cheia();
    for (HWND h : {g.faixa.estado, g.faixa.medidas, g.faixa.detalhe, g.gravacoes, g.gravar, g.conectar}) ShowWindow(h, cheia ? SW_HIDE : SW_SHOWNA);
    dispor_tela();
    const int fonte = 16 + std::max(54, largura_do_rotulo(g.r_fonte) + 12);
    por(g.r_fonte, 16, 20, fonte - 20, 20);
    por(g.fonte, fonte, 16, 240, 300);
    if (cheia)
        SetTimer(g.pagina, TIMER_PONTEIRO, 250, nullptr);
    else
        KillTimer(g.pagina, TIMER_PONTEIRO);
    mostrar_botoes();
    InvalidateRect(g.pagina, nullptr, TRUE);
}

LRESULT CALLBACK procedimento(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (comum(h, msg, wp, lp, r)) return r;
    switch (msg) {
        case WM_CREATE: {
            g.pagina = h;
            g.tela = CreateWindowExW(0, CLASSE_TELA, L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, h, nullptr, instancia(), nullptr);
            g.faixa.criar(h);
            // The creation order is the Tab order.
            g.r_fonte = rotulo(h, tr(L"Source"));
            g.fonte = opcoes(h, ID_FONTE);
            for (const wchar_t* f : {L"Tinkerglass (Screen Cast)", tr(L"DJI (USB network)")}) ComboBox_AddString(g.fonte, f);  // in Tipo's order
            g.origem.tipo = ler_texto(L"FonteLiveView") == L"dji" ? Origem::DJI : Origem::TINKERGLASS;
            ComboBox_SetCurSel(g.fonte, g.origem.tipo);
            // i18n: shown on a button, keep it short
            g.manual = botao(h, tr(L"DJI manual"), ID_MANUAL);
            g.cheia = botao(h, tr(L"Full screen (F11)"), ID_CHEIA);  // i18n: shown on a button, keep it short
            g.gravacoes = botao(h, tr(L"View recordings"), ID_GRAVACOES);
            g.gravar = botao(h, tr(L"Record"), ID_GRAVAR);
            g.conectar = botao(h, tr(L"Connect"), ID_CONECTAR, true);
            ao_mudar_tema();
            g.video.abrir(g.tela, liveview::LARGURA_IMAGEM, liveview::ALTURA_IMAGEM);
            g.faixa.mostrar(Tom::NORMAL, tr(L"Disconnected"));
            mostrar_situacao();
            mostrar_botoes();
            return 0;
        }
        case WM_SIZE: dispor(); return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            if (!em_tela_cheia()) g.faixa.pintar(dc, h);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wp == TIMER_PONTEIRO) conferir_ponteiro();
            if (wp == TIMER_SITUACAO && g.situacao == Situacao::LIGADO) {
                pedir_rede();
                if (!g.com_imagem) mostrar_situacao();
                if (g.gravacao == Gravacao::ANDANDO) {
                    const int s = (int)(agora() - g.gravando_desde);
                    escrever(g.faixa.detalhe, larga(formatar(tr("Recording for %02d:%02d"), s / 60, s % 60)), Tom::NORMAL);
                }
            }
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_MANUAL: ShellExecuteW(principal(), L"open", MANUAL, nullptr, nullptr, SW_SHOWNORMAL); break;
                case ID_CHEIA: alternar_tela_cheia(); break;
                case ID_GRAVACOES:
                    ShellExecuteW(principal(), L"open", pasta_dos_videos().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                case ID_GRAVAR: g.gravacao == Gravacao::NENHUMA ? gravar() : parar_gravacao(); break;
                case ID_FONTE:
                    if (HIWORD(wp) == CBN_SELCHANGE && !ligado()) {
                        g.origem = Origem();
                        g.origem.tipo = (Origem::Tipo)std::max(0, ComboBox_GetCurSel(g.fonte));
                        gravar_texto(L"FonteLiveView", g.origem.tipo == Origem::DJI ? L"dji" : L"tinkerglass");
                        mostrar_situacao();
                    }
                    break;
                case ID_CONECTAR: g.situacao == Situacao::DESLIGADO ? conectar() : desconectar(); break;
            }
            return 0;
        case WM_APP_EVENTO: {
            std::unique_ptr<std::string> t((std::string*)lp);
            const Evento e = (Evento)wp;
            if (e == Evento::INFO) return 0;  // only in the log
            g.ultimo = e;
            g.motivo = *t;
            if (e == Evento::PAROU)
                por_imagem(false);
            else if (g.situacao == Situacao::LIGADO)
                mostrar_situacao();
            return 0;
        }
        case WM_APP_IMAGEM:
            if (g.situacao == Situacao::LIGADO) por_imagem(true);
            return 0;
        case WM_APP_MEDIDAS: ao_medir(*std::unique_ptr<Medidas>((Medidas*)lp)); return 0;
        case WM_APP_GRAVADO: ao_gravar(*std::unique_ptr<Gravado>((Gravado*)lp)); return 0;
        case WM_APP_PAROU: ao_parar(); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND criar(HWND pai) {
    WNDCLASSEXW wc = {sizeof wc};
    wc.hInstance = instancia();
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpfnWndProc = procedimento;
    wc.lpszClassName = CLASSE;
    RegisterClassExW(&wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = tela;
    wc.lpszClassName = CLASSE_TELA;
    RegisterClassExW(&wc);
    return CreateWindowExW(WS_EX_CONTROLPARENT, CLASSE, L"LiveView", WS_CHILD | WS_CLIPCHILDREN | WS_GROUP, 0, 0, 10, 10, pai, nullptr,
                           instancia(), nullptr);
}

}  // namespace pagina_liveview
