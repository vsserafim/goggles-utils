// window.cpp: the Goggles Utils app (goggles-utils.exe). One window with four pages: LiveView, which shows
// and records what the goggles show; VTX, which sends them a screen or a window of the PC; DVR, which converts
// the recordings of the analog video; and the diagnostics, with the log of the three. At the bottom of all of them,
// the goggles USB network, the one of DJI's LiveView and of VTX to PC Sim. Changing pages does not interrupt the
// other one. Closed on the VTX page, while transmitting or in the middle of a conversion, the window goes to the
// Windows tray, and the app keeps running.
//
// On the command line: --source screen:N (N as goggles-utils-cli list numbers it, from 0),
// --source window:TEXT (part of the title) or --source program:NAME.exe, --transmit, --stop and
// --target tinkerglass, tinkerglass-n3 or visor (and @H:P after it, for a test receiver), for VTX, and
// --encoder nvidia or windows, to try one that is not the one that goes with the card; --connect and
// --liveview-source tinkerglass or dji (and @H:P after it), for LiveView; and --lang, with the language for this run.
// The Portuguese names, the former ones, work too. With the app already open, the second call passes its
// arguments on to it, and the source changes with the transmission on.

#include "window.h"
#include "ffmpeg_process.h"

#include "resources.h"

#include <shlobj.h>

#include <algorithm>
#include <memory>
#include <mutex>
#include <thread>

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

// The namespaces have names, and none is anonymous: MSVC takes the name of an anonymous one from the path of the file,
// and it goes into the executable through the RTTI of the lambdas, which made the binary change with the clone's folder.
namespace janela {

const wchar_t* CLASSE = L"goggles-utils.janela";
const wchar_t* CLASSE_DIAGNOSTICO = L"goggles-utils.diagnostico";
const wchar_t* CHAVE = L"Software\\Goggles Utils";
const wchar_t* FILA_DO_DVR = L"DvrFila";  // only while the app reopens in another language
const wchar_t* NOMES[] = {L"LiveView", L"VTX", L"DVR", N_(L"Diagnostics")};

enum : int { ID_AREA = 100, ID_MUDAR_REDE = 110, ID_COPIAR, ID_PASTA, ID_LINHAS, ID_LINGUA, ID_LICENCAS,  // ID_AREA + Area
             ID_ABRIR = 120, ID_TRANSMISSAO, ID_SAIR };                          // those of the tray; the installer uses 122
constexpr UINT WM_APP_REDE = WM_APP + 1, WM_APP_REGISTRO = WM_APP + 2, WM_APP_BANDEJA = WM_APP + 3;
constexpr UINT_PTR TIMER_REDE = 1;
constexpr int TOPO = 48, RODAPE = 44;  // in 96 DPI pixels
constexpr int LARGURA_DA_LINGUA = 170;
constexpr int LARGURA_INICIAL = 1180, ALTURA_INICIAL = 800, LARGURA_MINIMA = 900, ALTURA_MINIMA = 664;
constexpr ULONG_PTR COPIA_PEDIDO = 0x50435358;  // "PCSX"

struct {
    HINSTANCE inst = nullptr;
    HWND principal = nullptr, areas[AREAS] = {}, abas[AREAS] = {}, rede = nullptr, mudar_rede = nullptr, lingua = nullptr, foco = nullptr;
    HWND linhas = nullptr, copiar = nullptr, pasta = nullptr, licencas = nullptr;
    Faixa faixa;  // the one of the diagnostics
    Area area = Area::LIVEVIEW;
    bool cheia = false;
    WINDOWPLACEMENT antes_da_cheia = {sizeof(WINDOWPLACEMENT)};
    HWND foco_antes_da_cheia = nullptr;
    RedeUsb estado_rede;
    bool mudando_rede = false;  // netsh, through UAC, has not finished yet
    int largura_mudar_rede = 0;
    std::thread motor_rede;
    std::wstring recado_rede;  // in place of the network state, until the time below
    double recado_ate = 0;
    bool na_bandeja = false;  // the window is hidden, and the icon is in the tray
    bool lingua_escolhida = false;  // the list of languages closed with a choice, and not with Esc
    bool reabrir = false;     // the language changed, and the app exits and opens again
    UINT barra_criada = 0;    // the message that the taskbar was created again, without the icons
} g;

struct {  // shared by all the threads
    std::mutex m;
    std::wstring novo;  // not on the diagnostics page yet
    HANDLE arquivo = INVALID_HANDLE_VALUE;
    std::wstring pasta;
    std::string perfil;  // the person's folder, which does not go into the log
    bool avisou = false;
} g_registro;

bool bandeja(DWORD acao, UINT campos, const std::wstring& titulo = L"", const std::wstring& texto = L"");
void salvar_janela();
void dispor();

HINSTANCE instancia() { return g.inst; }
HWND principal() { return g.principal; }

// --- Settings -------------------------------------------------------------------------------

bool tem_dword(const wchar_t* nome, DWORD& v) {
    DWORD t = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, CHAVE, nome, RRF_RT_REG_DWORD, nullptr, &v, &t) == ERROR_SUCCESS;
}

DWORD ler_dword(const wchar_t* nome, DWORD padrao) {
    DWORD v;
    return tem_dword(nome, v) ? v : padrao;
}

void gravar(const wchar_t* nome, DWORD tipo, const void* dados, DWORD n) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, CHAVE, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExW(k, nome, 0, tipo, (const BYTE*)dados, n);
    RegCloseKey(k);
}

void gravar_dword(const wchar_t* nome, DWORD v) { gravar(nome, REG_DWORD, &v, sizeof v); }

void gravar_texto(const wchar_t* nome, const std::wstring& v) {
    gravar(nome, REG_SZ, v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}

std::wstring ler_texto(const wchar_t* nome) {
    DWORD t = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, CHAVE, nome, RRF_RT_REG_SZ, nullptr, nullptr, &t) != ERROR_SUCCESS) return L"";
    std::wstring v(t / sizeof(wchar_t) + 1, L'\0');
    t = (DWORD)(v.size() * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, CHAVE, nome, RRF_RT_REG_SZ, nullptr, v.data(), &t) != ERROR_SUCCESS) return L"";
    return v.c_str();
}

std::wstring pasta_dos_videos() {
    PWSTR p = nullptr;
    std::wstring pasta;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, KF_FLAG_CREATE, nullptr, &p))) pasta = std::wstring(p) + L"\\Goggles Utils";
    CoTaskMemFree(p);
    CreateDirectoryW(pasta.c_str(), nullptr);
    return pasta;
}

void apagar_ajuste(const wchar_t* nome) { RegDeleteKeyValueW(HKEY_CURRENT_USER, CHAVE, nome); }

// --- The log of what happened, and the page that shows it -------------------------------------

// The log is for pasting into a help request, which is public: the person's folder, with their name, becomes %USERPROFILE%.
void registrar(const char* area, std::string texto) {
    if (!g_registro.perfil.empty())
        for (size_t i = 0; (i = texto.find(g_registro.perfil, i)) != std::string::npos;) texto.replace(i, g_registro.perfil.size(), "%USERPROFILE%");
    SYSTEMTIME t;
    GetLocalTime(&t);
    const std::string linha = formatar("%02d:%02d:%02d  %-9s ", t.wHour, t.wMinute, t.wSecond, area) + texto + "\r\n";
    std::lock_guard<std::mutex> trava(g_registro.m);
    DWORD n = 0;
    if (g_registro.arquivo != INVALID_HANDLE_VALUE) WriteFile(g_registro.arquivo, linha.data(), (DWORD)linha.size(), &n, nullptr);
    g_registro.novo += larga(linha);
    if (!g_registro.avisou && g.principal) g_registro.avisou = PostMessageW(g.principal, WM_APP_REGISTRO, 0, 0) != FALSE;
}

std::string versao_do_windows() {
    const wchar_t* chave = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    wchar_t numero[32] = {};
    DWORD revisao = 0, t = sizeof numero;
    RegGetValueW(HKEY_LOCAL_MACHINE, chave, L"CurrentBuildNumber", RRF_RT_REG_SZ, nullptr, numero, &t);
    t = sizeof revisao;
    RegGetValueW(HKEY_LOCAL_MACHINE, chave, L"UBR", RRF_RT_REG_DWORD, nullptr, &revisao, &t);
    return utf8(numero) + "." + std::to_string(revisao);
}

// The one from the previous run is kept: it is the one that matters when the app has crashed.
void abrir_registro() {
    PWSTR p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) g_registro.pasta = std::wstring(p) + L"\\Goggles Utils";
    CoTaskMemFree(p);
    p = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &p))) g_registro.perfil = utf8(p);
    CoTaskMemFree(p);
    CreateDirectoryW(g_registro.pasta.c_str(), nullptr);
    // The names used up to 0.2.0, which would stay there forever, with the titles of the transmitted windows.
    for (const wchar_t* velho : {L"\\diagnostico.txt", L"\\diagnostico-anterior.txt"}) DeleteFileW((g_registro.pasta + velho).c_str());
    const std::wstring arquivo = g_registro.pasta + L"\\diagnostics.txt";
    MoveFileExW(arquivo.c_str(), (g_registro.pasta + L"\\diagnostics-previous.txt").c_str(), MOVEFILE_REPLACE_EXISTING);
    g_registro.arquivo = CreateFileW(arquivo.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS,
                                     FILE_ATTRIBUTE_NORMAL, nullptr);
    registrar("app", "Goggles Utils " GOGGLES_UTILS_VERSAO ", Windows " + versao_do_windows() + ", " + idioma::atual().codigo);
}

// Adds the new lines at the end, without touching what the user selected or where they are reading.
void mostrar_registro() {
    std::wstring novo;
    {
        std::lock_guard<std::mutex> t(g_registro.m);
        novo.swap(g_registro.novo);
        g_registro.avisou = false;
    }
    if (novo.empty()) return;
    DWORD de = 0, ate = 0;
    SendMessageW(g.linhas, EM_GETSEL, (WPARAM)&de, (LPARAM)&ate);
    const DWORD fim = (DWORD)GetWindowTextLengthW(g.linhas);
    const bool no_fim = de == ate && ate >= fim;
    const int linha = Edit_GetFirstVisibleLine(g.linhas);
    const bool visivel = area_visivel(Area::DIAGNOSTICO);
    if (visivel) SendMessageW(g.linhas, WM_SETREDRAW, FALSE, 0);
    Edit_SetSel(g.linhas, fim, fim);
    Edit_ReplaceSel(g.linhas, novo.c_str());
    if (!no_fim) {
        Edit_SetSel(g.linhas, de, ate);
        Edit_Scroll(g.linhas, linha - Edit_GetFirstVisibleLine(g.linhas), 0);
    }
    if (visivel) {
        SendMessageW(g.linhas, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g.linhas, nullptr, TRUE);
    }
}

void copiar_registro() {
    const std::wstring t = texto_de(g.linhas);
    bool copiou = false;
    if (OpenClipboard(g.principal)) {
        EmptyClipboard();
        const size_t n = (t.size() + 1) * sizeof(wchar_t);
        if (HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, n)) {
            if (void* p = GlobalLock(m)) {
                memcpy(p, t.c_str(), n);
                GlobalUnlock(m);
                copiou = SetClipboardData(CF_UNICODETEXT, m) != nullptr;
            }
            if (!copiou) GlobalFree(m);
        }
        CloseClipboard();
    }
    g.faixa.mostrar(copiou ? Tom::BOM : Tom::RUIM,
                    copiou ? tr(L"Log copied.") : tr(L"Not copied: another program is using the clipboard. Try again."));
}

LRESULT CALLBACK diagnostico(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (comum(h, msg, wp, lp, r)) return r;
    switch (msg) {
        case WM_CREATE:
            g.linhas = controle(h, WC_EDITW, L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_TABSTOP, ID_LINHAS);
            Edit_LimitText(g.linhas, 0x7ffffffe);
            g.faixa.criar(h);
            // i18n: a button; opens the folder with the licenses of the app and of what it uses
            g.licencas = botao(h, tr(L"Licenses"), ID_LICENCAS);
            g.pasta = botao(h, tr(L"Open the folder"), ID_PASTA);
            g.copiar = botao(h, tr(L"Copy the log"), ID_COPIAR, true);
            g.faixa.mostrar(Tom::NORMAL, tr(L"What happened since the app was opened"));
            escrever(g.faixa.medidas, larga(formatar(tr("Saved in %s"), "%LOCALAPPDATA%\\Goggles Utils\\diagnostics.txt")));
            escrever(g.faixa.detalhe, larga(formatar(tr("The one from the previous run is next to it, in %s."), "diagnostics-previous.txt")));
            return 0;
        case WM_SIZE: {
            const int l = sem_escala(LOWORD(lp)), topo = sem_escala(HIWORD(lp)) - Faixa::ALTURA;
            por(g.linhas, 17, 17, l - 34, topo - 34);
            SendMessageW(g.linhas, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(8), S(8)));
            // The two smaller ones stacked, as on LiveView, and with the same width.
            const int copiar = largura_do_botao(g.copiar, 160), pilha = largura_do_botao(g.licencas, largura_do_botao(g.pasta, 130));
            const int livre = l - 16 - copiar - 12 - pilha;
            por(g.copiar, l - 16 - copiar, topo + 24, copiar, 48);
            por(g.licencas, livre, topo + 15, pilha, 30);
            por(g.pasta, livre, topo + 51, pilha, 30);
            g.faixa.dispor(topo, livre);
            InvalidateRect(h, nullptr, TRUE);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            g.faixa.pintar(dc, h);
            contornar(dc, h, g.linhas);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == ID_LINHAS && (HIWORD(wp) == EN_SETFOCUS || HIWORD(wp) == EN_KILLFOCUS)) InvalidateRect(h, nullptr, FALSE);
            if (LOWORD(wp) == ID_COPIAR) copiar_registro();
            if (LOWORD(wp) == ID_PASTA) ShellExecuteW(g.principal, L"open", g_registro.pasta.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if (LOWORD(wp) == ID_LICENCAS) ShellExecuteW(g.principal, L"open", (pasta_do_executavel() + L"\\licenses").c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// --- The goggles USB network ----------------------------------------------------------------
// The indicator is checked every second, and follows the goggles as they come and go on USB. Setting up works at
// any time: whoever is looking for the goggles connects when the network becomes ready.

const RedeUsb& rede() { return g.estado_rede; }
bool mudando_rede() { return g.mudando_rede; }

void mostrar_rede() {
    const RedeUsb& r = g.estado_rede;
    if (agora() < g.recado_ate) {
        escrever(g.rede, g.recado_rede, Tom::RUIM);
    } else {
        const Tom tom = r.estado == RedeUsb::PRONTA       ? Tom::BOM
                        : r.estado == RedeUsb::CONFLITO   ? Tom::RUIM
                        : r.estado == RedeUsb::SEM_OCULOS ? Tom::SUAVE
                                                          : Tom::ESPERA;
        escrever(g.rede, larga(r.texto), tom);
    }
    escrever(g.mudar_rede, g.mudando_rede ? tr(L"Waiting for Windows…") : r.configurada ? tr(L"Undo the network") : tr(L"Set up the network"));
    habilitar(g.mudar_rede, !g.mudando_rede && (r.configurada || r.pode_configurar()));
    // The button is as wide as its text, which has just changed.
    if (const int l = largura_do_botao(g.mudar_rede, 170); l != g.largura_mudar_rede && g.areas[AREAS - 1]) {
        g.largura_mudar_rede = l;
        dispor();
    }
}

void conferir_rede() {
    const RedeUsb r = rede_usb();
    if (r != g.estado_rede) {
        g.estado_rede = r;
        registrar("network", r.texto);
    }
    mostrar_rede();
}

void recado_da_rede(const std::wstring& t) {
    g.recado_rede = t;
    g.recado_ate = agora() + 8;
    mostrar_rede();
}

void mudar_rede(bool configurar) {
    if (g.mudando_rede || g.motor_rede.joinable()) return;
    conferir_rede();  // the goggles may have left USB since the last second
    if (configurar ? !g.estado_rede.pode_configurar() : !g.estado_rede.configurada) return;
    if (!configurar && (pagina_vtx::usando_rede() || pagina_liveview::usando_rede())) {
        recado_da_rede(tr(L"Before undoing the network, disconnect LiveView and stop VTX: they would drop."));
        return;
    }
    g.mudando_rede = true;
    g.recado_ate = 0;
    mostrar_rede();
    const int indice = g.estado_rede.indice;
    const HWND h = g.principal;
    g.motor_rede = std::thread([indice, configurar, h] {
        PostMessageW(h, WM_APP_REDE, 0, (LPARAM) new std::string(rede_usb_mudar(indice, configurar, h)));
    });
}

void configurar_rede() { mudar_rede(true); }

// --- The tray -------------------------------------------------------------------------------
// The icon only exists while the window is hidden. It is where one sees what is running, opens the window, starts and
// stops the transmission, and exits.

bool bandeja(DWORD acao, UINT campos, const std::wstring& titulo, const std::wstring& texto) {
    NOTIFYICONDATAW n = {sizeof n};
    n.hWnd = g.principal;
    n.uID = 1;
    n.uFlags = campos;
    n.uCallbackMessage = WM_APP_BANDEJA;
    if (campos & NIF_ICON) LoadIconMetric(g.inst, MAKEINTRESOURCEW(IDI_GOGGLES_UTILS), LIM_SMALL, &n.hIcon);
    std::wstring dica = L"Goggles Utils";
    for (HWND h : g.abas) {
        const std::wstring t = texto_de(h);
        if (t.find(SEPARADOR) != std::wstring::npos) dica += L"\n" + t;
    }
    wcsncpy_s(n.szTip, dica.c_str(), _TRUNCATE);
    wcsncpy_s(n.szInfoTitle, titulo.c_str(), _TRUNCATE);
    wcsncpy_s(n.szInfo, texto.c_str(), _TRUNCATE);
    if (campos & NIF_INFO) LoadIconMetric(g.inst, MAKEINTRESOURCEW(IDI_GOGGLES_UTILS), LIM_LARGE, &n.hBalloonIcon);
    n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_RESPECT_QUIET_TIME;
    const bool certo = Shell_NotifyIconW(acao, &n) != FALSE;
    if (certo && acao == NIM_ADD) {
        n.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &n);
    }
    for (HICON i : {n.hIcon, n.hBalloonIcon})
        if (i) DestroyIcon(i);
    return certo;
}

void avisar_na_bandeja(const std::wstring& titulo, const std::wstring& texto) {
    if (g.na_bandeja) bandeja(NIM_MODIFY, NIF_INFO, titulo, texto);
}

// Takes the window out of the way, and everything that is running goes on.
void recolher() {
    tela_cheia(false);
    if (!bandeja(NIM_ADD, NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP)) {
        ShowWindow(g.principal, SW_MINIMIZE);  // without the icon, there would be no way to bring it back
        return;
    }
    g.na_bandeja = true;
    salvar_janela();
    pagina_vtx::salvar_ajustes();
    ShowWindow(g.principal, SW_HIDE);
    registrar("app", tr("the window went to the tray"));
    if (ler_dword(L"AvisouBandeja", 0)) return;
    gravar_dword(L"AvisouBandeja", 1);
    avisar_na_bandeja(tr(L"Goggles Utils is still running here"), tr(L"Click the icon to open the window. To close it for good, right-click and choose Exit."));
}

void tirar_da_bandeja() {
    if (g.na_bandeja) bandeja(NIM_DELETE, 0);
    g.na_bandeja = false;
}

void abrir_janela() {
    ShowWindow(g.principal, IsIconic(g.principal) ? SW_RESTORE : SW_SHOW);
    tirar_da_bandeja();
    SetForegroundWindow(g.principal);
}

void menu_da_bandeja(int x, int y) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, ID_ABRIR, tr(L"Open Goggles Utils"));
    AppendMenuW(m, MF_STRING, ID_TRANSMISSAO, pagina_vtx::transmitindo() ? tr(L"Stop transmitting") : tr(L"Transmit"));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, ID_SAIR, tr(L"Exit"));
    SetMenuDefaultItem(m, ID_ABRIR, FALSE);
    SetForegroundWindow(g.principal);  // without this, the menu does not go away on a click outside it
    TrackPopupMenuEx(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | (GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN), x, y,
                     g.principal, nullptr);
    PostMessageW(g.principal, WM_NULL, 0, 0);
    DestroyMenu(m);
}

void mudar_transmissao() {
    Pedido p;
    (pagina_vtx::transmitindo() ? p.parar : p.transmitir) = true;
    pagina_vtx::atender(p);
    // If it did not start, the reason is on the page.
    if (p.transmitir && !pagina_vtx::transmitindo()) {
        mostrar_area(Area::VTX);
        abrir_janela();
    }
}

// --- The pages and full screen --------------------------------------------------------------

void dispor() {
    RECT r;
    GetClientRect(g.principal, &r);
    for (HWND h : g.abas) ShowWindow(h, g.cheia ? SW_HIDE : SW_SHOWNA);
    for (HWND h : {g.rede, g.mudar_rede, g.lingua}) ShowWindow(h, g.cheia ? SW_HIDE : SW_SHOWNA);
    const int topo = g.cheia ? 0 : S(TOPO), rodape = g.cheia ? 0 : S(RODAPE);
    if (!g.cheia) {
        int x = S(8);
        for (HWND h : g.abas) {
            const int w = largura_da_aba(h);
            SetWindowPos(h, nullptr, x, 0, w, topo, SWP_NOZORDER | SWP_NOACTIVATE);
            x += w;
        }
        const int l = sem_escala(r.right), a = sem_escala(r.bottom), botao = largura_do_botao(g.mudar_rede, 170);
        por(g.mudar_rede, l - 16 - botao, a - RODAPE + 7, botao, 30);
        por(g.rede, 16, a - RODAPE + 13, l - 16 - botao - 32, 20);
        // In a narrow window, with everything running, the room goes to the names of the pages.
        por(g.lingua, l - 16 - LARGURA_DA_LINGUA, 10, LARGURA_DA_LINGUA, 300);
        ShowWindow(g.lingua, sem_escala(x) + 16 <= l - 16 - LARGURA_DA_LINGUA ? SW_SHOWNA : SW_HIDE);
    }
    for (HWND h : g.areas) SetWindowPos(h, nullptr, 0, topo, r.right, std::max(0L, r.bottom - topo - rodape), SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(g.principal, nullptr, TRUE);
}

bool area_visivel(Area a) { return g.area == a && g.areas[(int)a] && IsWindowVisible(g.areas[(int)a]); }

void mostrar_area(Area a) {
    tela_cheia(false);
    g.area = a;
    for (int i = 0; i < AREAS; i++) {
        const bool esta = i == (int)a;
        Button_SetCheck(g.abas[i], esta ? BST_CHECKED : BST_UNCHECKED);
        // Only the chosen tab gets Tab; between them, the arrows. And the focus does not stay on a tab or page that is gone.
        const LONG_PTR e = GetWindowLongPtrW(g.abas[i], GWL_STYLE);
        SetWindowLongPtrW(g.abas[i], GWL_STYLE, esta ? e | WS_TABSTOP : e & ~(LONG_PTR)WS_TABSTOP);
        if (!esta && (g.abas[i] == GetFocus() || IsChild(g.areas[i], GetFocus()))) SetFocus(g.abas[(int)a]);
        ShowWindow(g.areas[i], esta ? SW_SHOWNA : SW_HIDE);
    }
    gravar_dword(L"Area", (DWORD)a);
    pagina_vtx::ao_ativar();
}

void atividade(Area a, const std::wstring& texto, Tom tom) {
    const HWND h = g.abas[(int)a];
    const std::wstring t = tr(NOMES[(int)a]) + (texto.empty() ? L"" : SEPARADOR + texto), antes = texto_de(h);
    escrever(h, t, tom);
    if (t == antes) return;
    if (g.mudar_rede) dispor();
    if (g.na_bandeja) bandeja(NIM_MODIFY, NIF_TIP | NIF_SHOWTIP);
}

// --- The language ---------------------------------------------------------------------------
// Changing the language closes the app and opens it again. So it only works with everything stopped, and only for a
// choice confirmed in the open list: with it closed, the mouse wheel does nothing, and the arrows and letters open it.
// What is waiting in the DVR list goes over to the new window.

bool parado() { return !pagina_liveview::ligado() && !pagina_vtx::transmitindo() && !pagina_dvr::convertendo() && !g.mudando_rede; }

void mudar_lingua() {
    const int i = ComboBox_GetCurSel(g.lingua);
    if (g.reabrir || i == idioma::estado().qual) return;
    if (i < 0 || !g.lingua_escolhida || !parado()) {
        ComboBox_SetCurSel(g.lingua, idioma::estado().qual);
        return;
    }
    gravar_texto(idioma::AJUSTE, larga(idioma::LINGUAS[i].codigo));
    if (const std::wstring fila = pagina_dvr::fila(); !fila.empty()) gravar_texto(FILA_DO_DVR, fila);
    g.reabrir = true;
    PostMessageW(g.principal, WM_COMMAND, ID_SAIR, 0);
}

// Tells whether the message dies here.
bool lingua_fechada(const MSG& m) {
    if (m.hwnd != g.lingua || ComboBox_GetDroppedState(g.lingua)) return false;
    if (m.message == WM_MOUSEWHEEL) return true;
    const bool seta = m.message == WM_KEYDOWN && ((m.wParam >= VK_PRIOR && m.wParam <= VK_DOWN));
    if (seta || (m.message == WM_CHAR && m.wParam > L' ')) ComboBox_ShowDropdown(g.lingua, TRUE);
    return seta;
}

void abrir_de_novo() {
    wchar_t exe[32768] = {};
    GetModuleFileNameW(nullptr, exe, (DWORD)std::size(exe));
    STARTUPINFOW s = {sizeof s};
    PROCESS_INFORMATION p = {};
    if (!CreateProcessW(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return;
    AllowSetForegroundWindow(p.dwProcessId);
    CloseHandle(p.hThread);
    CloseHandle(p.hProcess);
}

bool em_tela_cheia() { return g.cheia; }

void tela_cheia(bool sim) {
    if (sim == g.cheia) return;
    const LONG_PTR estilo = GetWindowLongPtrW(g.principal, GWL_STYLE);
    if (sim) {
        MONITORINFO mi = {sizeof mi};
        if (!GetWindowPlacement(g.principal, &g.antes_da_cheia) ||
            !GetMonitorInfoW(MonitorFromWindow(g.principal, MONITOR_DEFAULTTONEAREST), &mi))
            return;
        g.cheia = true;
        g.foco_antes_da_cheia = GetFocus();
        SetWindowLongPtrW(g.principal, GWL_STYLE, estilo & ~(LONG_PTR)WS_OVERLAPPEDWINDOW);
        const RECT& m = mi.rcMonitor;
        SetWindowPos(g.principal, HWND_TOP, m.left, m.top, m.right - m.left, m.bottom - m.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        SetFocus(g.principal);
    } else {
        g.cheia = false;
        SetWindowLongPtrW(g.principal, GWL_STYLE, estilo | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(g.principal, &g.antes_da_cheia);
        SetWindowPos(g.principal, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    dispor();
    if (!sim) SetFocus(IsChild(g.principal, g.foco_antes_da_cheia) ? g.foco_antes_da_cheia : g.abas[(int)g.area]);
}

// --- The window -----------------------------------------------------------------------------

void salvar_janela() {
    WINDOWPLACEMENT wp = g.antes_da_cheia;
    if (!g.cheia) GetWindowPlacement(g.principal, &wp);
    const RECT& r = wp.rcNormalPosition;
    gravar_dword(L"X", (DWORD)r.left);
    gravar_dword(L"Y", (DWORD)r.top);
    // The size is saved in 96 DPI: the window may open on a screen with another scale.
    gravar_dword(L"Largura", (DWORD)sem_escala(r.right - r.left));
    gravar_dword(L"Altura", (DWORD)sem_escala(r.bottom - r.top));
    gravar_dword(L"Maximizada", wp.showCmd == SW_SHOWMAXIMIZED || (wp.flags & WPF_RESTORETOMAXIMIZED) ? 1 : 0);
}

// Where the window was, if that place still exists; otherwise, where Windows put it. Always whole on the screen.
void por_no_lugar(HWND h) {
    DWORD x, y;
    if (tem_dword(L"X", x) && tem_dword(L"Y", y)) {
        const POINT p = {(LONG)(int)x + 40, (LONG)(int)y + 20};
        if (MonitorFromPoint(p, MONITOR_DEFAULTTONULL)) SetWindowPos(h, nullptr, (int)x, (int)y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    // Only now is the scale of the screen it is on known.
    if (GetDpiForWindow(h) != dpi()) mudar_escala(h, GetDpiForWindow(h));
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
    const RECT& t = mi.rcWork;
    RECT r;
    GetWindowRect(h, &r);
    const LONG w = std::min((LONG)S((int)ler_dword(L"Largura", LARGURA_INICIAL)), t.right - t.left),
               a = std::min((LONG)S((int)ler_dword(L"Altura", ALTURA_INICIAL)), t.bottom - t.top);
    SetWindowPos(h, nullptr, std::max(t.left, std::min(r.left, t.right - w)), std::max(t.top, std::min(r.top, t.bottom - a)), w, a,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

Pedido ler_pedido(const wchar_t* linha) {
    Pedido p;
    int n = 0;
    LPWSTR* a = CommandLineToArgvW(linha, &n);
    for (int i = 1; a && i < n; i++) {
        const std::wstring s = a[i];
        auto e = [&](const wchar_t* nome, const wchar_t* em_portugues) { return s == nome || s == em_portugues; };
        if (e(L"--target", L"--destino") && i + 1 < n) p.destino = utf8(a[++i]);
        else if (e(L"--encoder", L"--codificador") && i + 1 < n) p.encoder = utf8(a[++i]);
        else if (e(L"--liveview-source", L"--fonte-liveview") && i + 1 < n) p.fonte_liveview = utf8(a[++i]);
        else if (e(L"--source", L"--fonte") && i + 1 < n) p.fonte = a[++i];
        else if (e(L"--transmit", L"--transmitir")) p.transmitir = true;
        else if (e(L"--stop", L"--parar")) p.parar = true;
        else if (e(L"--connect", L"--conectar")) p.conectar = true;
        else if (e(L"--lang", L"--idioma") && i + 1 < n) p.lingua = a[++i];
    }
    LocalFree(a);
    return p;
}

void atender(const Pedido& p) {
    if (p.transmitir || p.parar || !p.fonte.empty()) mostrar_area(Area::VTX);
    if (p.conectar) {
        mostrar_area(Area::LIVEVIEW);
        if (g.na_bandeja) abrir_janela();  // the video is there to be seen
    }
    pagina_vtx::atender(p);
    pagina_liveview::atender(p);
}

void ao_mudar_tema() {
    const Cores antes = cores();
    ler_tema();
    if (memcmp(&antes, &cores(), sizeof antes) == 0) return;
    vestir_janela(g.principal);
    pagina_liveview::ao_mudar_tema();
    pagina_vtx::ao_mudar_tema();
    RedrawWindow(g.principal, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

// Hides the window and waits for the recording to finish and the engines to stop.
void encerrar() {
    salvar_janela();
    pagina_vtx::salvar_ajustes();
    tirar_da_bandeja();
    ShowWindow(g.principal, SW_HIDE);
    pagina_liveview::encerrar();
    pagina_vtx::encerrar();
    pagina_dvr::encerrar();
    if (g.motor_rede.joinable()) g.motor_rede.join();  // with UAC open, the answer to it
    registrar("app", tr("end"));
    DestroyWindow(g.principal);
}

LRESULT CALLBACK procedimento(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (g.principal && comum(h, msg, wp, lp, r)) return r;
    if (msg == g.barra_criada && g.na_bandeja) {
        bandeja(NIM_ADD, NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP);
        return 0;
    }
    switch (msg) {
        case WM_CREATE: {
            g.principal = h;
            mudar_escala(h, GetDpiForWindow(h));
            const Pedido& pedido = *(const Pedido*)((const CREATESTRUCTW*)lp)->lpCreateParams;
            // The creation order is the Tab order.
            for (int i = 0; i < AREAS; i++)
                g.abas[i] = controle(h, WC_BUTTONW, tr(NOMES[i]), BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i ? 0 : WS_GROUP), ID_AREA + i);
            g.areas[0] = pagina_liveview::criar(h);
            g.areas[1] = pagina_vtx::criar(h, pedido.fonte);
            g.areas[2] = pagina_dvr::criar(h);
            g.areas[3] = CreateWindowExW(WS_EX_CONTROLPARENT, CLASSE_DIAGNOSTICO, tr(NOMES[3]), WS_CHILD | WS_CLIPCHILDREN | WS_GROUP, 0, 0,
                                         10, 10, h, nullptr, g.inst, nullptr);
            g.rede = rotulo(h, L"", Tom::SUAVE, true);
            g.lingua = opcoes(h, ID_LINGUA);
            for (const idioma::Lingua& l : idioma::LINGUAS) ComboBox_AddString(g.lingua, l.nome);
            ComboBox_SetCurSel(g.lingua, idioma::estado().qual);
            g.mudar_rede = botao(h, tr(L"Set up the network"), ID_MUDAR_REDE);
            vestir_janela(h);
            conferir_rede();
            SetTimer(h, TIMER_REDE, 1000, nullptr);
            return 0;
        }
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED && g.mudar_rede) dispor();
            return 0;
        case WM_GETMINMAXINFO: {
            if (g.cheia) break;
            RECT m = {0, 0, S(LARGURA_MINIMA), S(ALTURA_MINIMA)};
            AdjustWindowRectExForDpi(&m, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi());
            ((MINMAXINFO*)lp)->ptMinTrackSize = {m.right - m.left, m.bottom - m.top};
            return 0;
        }
        case WM_DPICHANGED: {
            // On going from one screen to another with a different scale. Windows copies what the window showed
            // to the new place, and pieces would be left at the old position: that is why it is redrawn whole.
            mudar_escala(h, HIWORD(wp));
            const RECT* n = (const RECT*)lp;
            SetWindowPos(h, nullptr, n->left, n->top, n->right - n->left, n->bottom - n->top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
            pagina_liveview::ao_mudar_tema();
            pagina_vtx::ao_mudar_tema();
            dispor();
            RedrawWindow(h, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
            return 0;
        }
        case WM_SETTINGCHANGE:
        case WM_SYSCOLORCHANGE:
        case WM_THEMECHANGED:
            if (g.areas[AREAS - 1]) ao_mudar_tema();
            break;
        case WM_ACTIVATE:
            if (LOWORD(wp) == WA_INACTIVE) {
                if (IsChild(h, GetFocus())) g.foco = GetFocus();
            } else if (g.areas[AREAS - 1]) {
                pagina_vtx::ao_ativar();
            }
            break;
        case WM_SETFOCUS:
            // The focus goes back to whoever had it: without this, Tab would start over at every change of window.
            if (!g.cheia && g.foco && IsWindowVisible(g.foco) && IsWindowEnabled(g.foco)) SetFocus(g.foco);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            RECT c;
            GetClientRect(h, &c);
            const RECT topo = {0, 0, c.right, S(TOPO)}, rodape = {0, c.bottom - S(RODAPE), c.right, c.bottom},
                       risco = {0, rodape.top, c.right, rodape.top + std::max(1, S(1))};
            FillRect(dc, &topo, pincel(cores().painel));
            FillRect(dc, &rodape, pincel(cores().painel));
            FillRect(dc, &risco, pincel(cores().campo));
            EndPaint(h, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wp == TIMER_REDE) conferir_rede();
            habilitar(g.lingua, parado());
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id >= ID_AREA && id < ID_AREA + AREAS && HIWORD(wp) == BN_CLICKED) {
                if ((int)g.area != id - ID_AREA) mostrar_area((Area)(id - ID_AREA));
            } else if (id == ID_LINGUA) {
                if (HIWORD(wp) == CBN_DROPDOWN || HIWORD(wp) == CBN_SELENDCANCEL) g.lingua_escolhida = false;
                if (HIWORD(wp) == CBN_SELENDOK) g.lingua_escolhida = ComboBox_GetDroppedState(g.lingua);
                if (HIWORD(wp) == CBN_CLOSEUP || (HIWORD(wp) == CBN_SELCHANGE && !ComboBox_GetDroppedState(g.lingua))) mudar_lingua();
            } else if (id == ID_MUDAR_REDE) {
                mudar_rede(!g.estado_rede.configurada);
            } else if (id == ID_ABRIR) {
                abrir_janela();
            } else if (id == ID_TRANSMISSAO) {
                mudar_transmissao();
            } else if (id == ID_SAIR) {
                encerrar();
            }
            return 0;
        }
        case WM_APP_BANDEJA:
            if (LOWORD(lp) == NIN_SELECT || LOWORD(lp) == NIN_KEYSELECT || LOWORD(lp) == NIN_BALLOONUSERCLICK) abrir_janela();
            if (LOWORD(lp) == WM_CONTEXTMENU) menu_da_bandeja(GET_X_LPARAM(wp), GET_Y_LPARAM(wp));
            return 0;
        case WM_APP_REDE: {
            std::unique_ptr<std::string> erro((std::string*)lp);
            if (g.motor_rede.joinable()) g.motor_rede.join();
            g.mudando_rede = false;
            if (!erro->empty()) {
                registrar("network", *erro);
                recado_da_rede(capitalizar(larga(*erro)));
            }
            conferir_rede();
            pagina_liveview::ao_mudar_rede(*erro);
            return 0;
        }
        case WM_APP_REGISTRO: mostrar_registro(); return 0;
        case WM_COPYDATA: {
            const COPYDATASTRUCT* c = (const COPYDATASTRUCT*)lp;
            if (c->dwData != COPIA_PEDIDO || c->cbData < sizeof(wchar_t)) return FALSE;
            atender(ler_pedido(std::wstring((const wchar_t*)c->lpData, c->cbData / sizeof(wchar_t) - 1).c_str()));
            return TRUE;
        }
        case WM_QUERYENDSESSION: return TRUE;
        case WM_ENDSESSION:
            if (wp) encerrar();
            return 0;
        case WM_CLOSE:
            // Already in the tray, the one asking is another program, and not the person.
            if (!g.na_bandeja && (g.area == Area::VTX || pagina_vtx::transmitindo() || pagina_dvr::convertendo()))
                recolher();
            else
                encerrar();
            return 0;
        case WM_DESTROY:
            KillTimer(h, TIMER_REDE);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// The shortcuts work on any page and with the focus on any control.
bool atalho(const MSG& m) {
    if (lingua_fechada(m)) return true;
    if (m.message != WM_KEYDOWN) return false;
    if (m.wParam == VK_F11) {
        if (g.area == Area::LIVEVIEW) pagina_liveview::alternar_tela_cheia();
        return true;
    }
    if (m.wParam == VK_ESCAPE && g.cheia) {
        tela_cheia(false);
        return true;
    }
    if (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 && m.wParam >= '1' && m.wParam < '1' + AREAS) {
        mostrar_area((Area)(m.wParam - '1'));
        return true;
    }
    return false;
}

// With the app already open, only passes on to it what was asked for.
int repassar(const std::wstring& linha, bool com_pedido) {
    HWND outro = nullptr;
    for (int i = 0; i < 50 && !outro; i++, Sleep(100)) outro = FindWindowW(CLASSE, nullptr);  // it may be opening
    if (!outro) return 1;
    if (com_pedido) {
        COPYDATASTRUCT c = {COPIA_PEDIDO, (DWORD)((linha.size() + 1) * sizeof(wchar_t)), (void*)linha.c_str()};
        DWORD_PTR r = 0;
        SendMessageTimeoutW(outro, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 5000, &r);
    } else {
        DWORD processo = 0;
        DWORD_PTR r = 0;
        GetWindowThreadProcessId(outro, &processo);
        AllowSetForegroundWindow(processo);
        SendMessageTimeoutW(outro, WM_COMMAND, ID_ABRIR, 0, SMTO_ABORTIFHUNG, 5000, &r);
    }
    return 0;
}

void registrar_classe(const wchar_t* nome, WNDPROC f) {
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = f;
    wc.hInstance = g.inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(g.inst, MAKEINTRESOURCEW(IDI_GOGGLES_UTILS));
    wc.hIconSm = (HICON)LoadImageW(g.inst, MAKEINTRESOURCEW(IDI_GOGGLES_UTILS), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                   GetSystemMetrics(SM_CYSMICON), 0);
    wc.lpszClassName = nome;
    RegisterClassExW(&wc);
}

int rodar(HINSTANCE inst, int mostrar) {
    g.inst = inst;
    const std::wstring linha = GetCommandLineW();
    const Pedido pedido = ler_pedido(linha.c_str());
    if (!pedido.lingua.empty()) idioma::usar(pedido.lingua);
    HANDLE unico = CreateMutexW(nullptr, FALSE, L"Local\\goggles-utils.aplicativo");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return repassar(linha, pedido.pede());
    INITCOMMONCONTROLSEX icc = {sizeof icc, ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    ler_tema();
    abrir_registro();
    g.barra_criada = RegisterWindowMessageW(L"TaskbarCreated");
    registrar_classe(CLASSE, procedimento);
    registrar_classe(CLASSE_DIAGNOSTICO, diagnostico);

    const HWND h = CreateWindowExW(WS_EX_CONTROLPARENT, CLASSE, L"Goggles Utils", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
                                   CW_USEDEFAULT, 900, 600, nullptr, nullptr, inst, (void*)&pedido);
    if (!h) return 1;
    por_no_lugar(h);
    const bool normal = mostrar == SW_SHOWNORMAL || mostrar == SW_SHOWDEFAULT;
    ShowWindow(h, normal && ler_dword(L"Maximizada", 0) ? SW_SHOWMAXIMIZED : mostrar);
    mostrar_area((Area)std::min<DWORD>(ler_dword(L"Area", 0), AREAS - 1));
    SetFocus(g.area == Area::LIVEVIEW ? pagina_liveview::botao_principal() : g.abas[(int)g.area]);
    UpdateWindow(h);
    atender(pedido);
    if (const std::wstring fila = ler_texto(FILA_DO_DVR); !fila.empty()) {
        apagar_ajuste(FILA_DO_DVR);
        pagina_dvr::receber_fila(fila);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!atalho(msg) && !IsDialogMessageW(h, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    WSACleanup();
    CoUninitialize();
    CloseHandle(unico);
    if (g.reabrir) abrir_de_novo();
    return (int)msg.wParam;
}

}  // namespace janela

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int mostrar) { return janela::rodar(inst, mostrar); }
