// theme.cpp: the colors, the fonts and the drawing of the app's controls. They are the Windows common controls,
// with their keyboard and screen reader support, in the dark theme: the lists and the scroll bars through the
// dark mode of the system, and the buttons, the checkboxes and the names of the pages drawn here. With high
// contrast on, the colors the user chose in Windows apply.

#include "window.h"

#include <dwmapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <map>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "uxtheme.lib")

namespace janela {

// What the GWLP_USERDATA of a control holds: the tone of a text, and the role of a button.
enum : LONG_PTR { TOM = 0x0f, NO_PAINEL = 0x10, APAGADO = 0x20, PRIMARIO = 0x100 };

struct {
    UINT dpi = 96;
    HFONT fonte = nullptr, negrito = nullptr, simbolos = nullptr;
    bool contraste = false;
    Cores cores = {};
    std::map<COLORREF, HBRUSH> pinceis;
} g_tema;

const Cores& cores() { return g_tema.cores; }
bool alto_contraste() { return g_tema.contraste; }
int S(int x) { return MulDiv(x, (int)g_tema.dpi, 96); }
int sem_escala(int x) { return MulDiv(x, 96, (int)g_tema.dpi); }
UINT dpi() { return g_tema.dpi; }
HFONT fonte() { return g_tema.fonte; }
HFONT negrito() { return g_tema.negrito; }

COLORREF cor(Tom t) {
    const Cores& c = g_tema.cores;
    switch (t) {
        case Tom::SUAVE: return c.suave;
        case Tom::BOM: return c.bom;
        case Tom::ESPERA: return c.espera;
        case Tom::RUIM: return c.ruim;
        default: return c.texto;
    }
}

HBRUSH pincel(COLORREF c) {
    HBRUSH& b = g_tema.pinceis[c];
    if (!b) b = CreateSolidBrush(c);
    return b;
}

void ler_tema() {
    HIGHCONTRASTW hc = {sizeof hc};
    g_tema.contraste = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
    Cores& c = g_tema.cores;
    if (g_tema.contraste) {
        c.fundo = c.painel = c.campo = GetSysColor(COLOR_WINDOW);
        c.borda = c.texto = c.suave = c.bom = c.espera = c.ruim = GetSysColor(COLOR_WINDOWTEXT);
        c.apagado = GetSysColor(COLOR_GRAYTEXT);
        c.destaque = c.escolhida = GetSysColor(COLOR_HIGHLIGHT);
        c.no_destaque = GetSysColor(COLOR_HIGHLIGHTTEXT);
    } else {
        // The text has at least 4.5:1 over the background, the panel and the field, and the border, at least 3:1.
        c.fundo = RGB(22, 25, 29);
        c.painel = RGB(31, 35, 41);
        c.campo = RGB(38, 43, 50);
        c.escolhida = RGB(84, 56, 30);
        c.borda = RGB(122, 130, 141);
        c.texto = RGB(238, 241, 244);
        c.suave = RGB(174, 182, 191);
        c.apagado = RGB(127, 135, 144);
        c.destaque = RGB(255, 138, 31);
        c.no_destaque = RGB(22, 25, 29);
        c.bom = RGB(95, 211, 138);
        c.espera = RGB(242, 193, 78);
        c.ruim = RGB(255, 133, 133);
    }
    // The dark mode of the common controls has no public API: uxtheme gives it by number, since Windows
    // 10 1903. Where it is missing, the lists stay light, and just as readable.
    const HMODULE u = GetModuleHandleW(L"uxtheme.dll");
    using DefinirModo = int(WINAPI*)(int);
    using Atualizar = void(WINAPI*)();
    if (auto f = u ? (DefinirModo)(void*)GetProcAddress(u, MAKEINTRESOURCEA(135)) : nullptr) f(g_tema.contraste ? 0 : 2);  // 2: always
    if (auto f = u ? (Atualizar)(void*)GetProcAddress(u, MAKEINTRESOURCEA(136)) : nullptr) f();
}

static void tema_do_controle(HWND h, const wchar_t* escuro) {
    using Permitir = bool(WINAPI*)(HWND, bool);
    const HMODULE u = GetModuleHandleW(L"uxtheme.dll");
    if (auto f = u ? (Permitir)(void*)GetProcAddress(u, MAKEINTRESOURCEA(133)) : nullptr) f(h, !g_tema.contraste);
    SetWindowTheme(h, g_tema.contraste ? nullptr : escuro, nullptr);
}

static bool da_classe(HWND h, const wchar_t* classe) {
    wchar_t c[32] = {};
    GetClassNameW(h, c, (int)std::size(c));
    return lstrcmpiW(c, classe) == 0;
}

static void vestir(HWND h) {
    if (da_classe(h, WC_COMBOBOXW)) {
        tema_do_controle(h, L"DarkMode_CFD");
        COMBOBOXINFO i = {sizeof i};
        if (GetComboBoxInfo(h, &i)) tema_do_controle(i.hwndList, L"DarkMode_Explorer");
    } else if (da_classe(h, WC_LISTVIEWW)) {
        tema_do_controle(h, L"DarkMode_Explorer");
        ListView_SetBkColor(h, g_tema.cores.campo);
        ListView_SetTextBkColor(h, g_tema.cores.campo);
        ListView_SetTextColor(h, g_tema.cores.texto);
    } else if (da_classe(h, WC_EDITW)) {
        tema_do_controle(h, L"DarkMode_Explorer");
    }
}

void vestir_janela(HWND h) {
    const BOOL sim = !g_tema.contraste;
    DwmSetWindowAttribute(h, 20, &sim, sizeof sim);  // DWMWA_USE_IMMERSIVE_DARK_MODE
    EnumChildWindows(h, [](HWND f, LPARAM) -> BOOL { return vestir(f), TRUE; }, 0);
}

void mudar_escala(HWND h, UINT dpi) {
    g_tema.dpi = dpi;
    NONCLIENTMETRICSW nm = {sizeof nm};
    SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof nm, &nm, 0, dpi);
    const HFONT velhas[] = {g_tema.fonte, g_tema.negrito, g_tema.simbolos};
    LOGFONTW f = nm.lfMessageFont;
    f.lfHeight = -S(14);
    g_tema.fonte = CreateFontIndirectW(&f);
    f.lfWeight = FW_SEMIBOLD;
    g_tema.negrito = CreateFontIndirectW(&f);
    f.lfWeight = FW_NORMAL;
    lstrcpynW(f.lfFaceName, L"Segoe MDL2 Assets", LF_FACESIZE);
    g_tema.simbolos = CreateFontIndirectW(&f);
    EnumChildWindows(h, [](HWND c, LPARAM p) -> BOOL {
        const HFONT tinha = (HFONT)SendMessageW(c, WM_GETFONT, 0, 0);
        const bool era_negrito = tinha && tinha == ((const HFONT*)p)[1];
        if (tinha) SendMessageW(c, WM_SETFONT, (WPARAM)(era_negrito ? g_tema.negrito : g_tema.fonte), TRUE);
        return TRUE;
    }, (LPARAM)velhas);
    for (HFONT v : velhas)
        if (v) DeleteObject(v);
}

// --- Controls -------------------------------------------------------------------------------

HWND controle(HWND pai, const wchar_t* classe, const wchar_t* texto, DWORD estilo, int id, DWORD ex) {
    HWND h = CreateWindowExW(ex, classe, texto, WS_CHILD | WS_VISIBLE | estilo, 0, 0, 10, 10, pai, (HMENU)(INT_PTR)id, instancia(), nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)g_tema.fonte, FALSE);
    vestir(h);
    return h;
}

HWND rotulo(HWND pai, const wchar_t* texto, Tom tom, bool no_painel) {
    HWND h = controle(pai, WC_STATICW, texto, SS_LEFT | SS_NOPREFIX | (no_painel ? SS_ENDELLIPSIS : 0));
    SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)tom | (no_painel ? NO_PAINEL : 0));
    return h;
}

HWND botao(HWND pai, const wchar_t* texto, int id, bool primario) {
    HWND h = controle(pai, WC_BUTTONW, texto, BS_PUSHBUTTON | WS_TABSTOP, id);
    if (primario) {
        SetWindowLongPtrW(h, GWLP_USERDATA, PRIMARIO);
        SendMessageW(h, WM_SETFONT, (WPARAM)g_tema.negrito, FALSE);
    }
    return h;
}

HWND caixa(HWND pai, const wchar_t* texto, int id, bool ligada) {
    HWND h = controle(pai, WC_BUTTONW, texto, BS_AUTOCHECKBOX | BS_MULTILINE | WS_TABSTOP, id);
    Button_SetCheck(h, ligada ? BST_CHECKED : BST_UNCHECKED);
    return h;
}

HWND opcoes(HWND pai, int id) { return controle(pai, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, id); }

void por(HWND h, int x, int y, int w, int a) {
    SetWindowPos(h, nullptr, S(x), S(y), S(w), S(a), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS);
}

std::wstring texto_de(HWND h) {
    std::wstring t((size_t)GetWindowTextLengthW(h) + 1, L'\0');
    t.resize((size_t)GetWindowTextW(h, t.data(), (int)t.size()));
    return t;
}

static void marcar(HWND h, LONG_PTR mascara, LONG_PTR valor) {
    const LONG_PTR antes = GetWindowLongPtrW(h, GWLP_USERDATA), novo = (antes & ~mascara) | valor;
    if (novo == antes) return;
    SetWindowLongPtrW(h, GWLP_USERDATA, novo);
    InvalidateRect(h, nullptr, TRUE);
}

void escrever(HWND h, const std::wstring& texto) {
    if (texto_de(h) != texto) SetWindowTextW(h, texto.c_str());
}

void escrever(HWND h, const std::wstring& texto, Tom tom) {
    marcar(h, TOM, (LONG_PTR)tom);
    escrever(h, texto);
}

void habilitar(HWND h, bool sim) {
    // Windows paints disabled text with a light relief, which cannot be read on dark: the label only changes color.
    if (da_classe(h, WC_STATICW)) {
        marcar(h, APAGADO, sim ? 0 : APAGADO);
        return;
    }
    if (sim == (IsWindowEnabled(h) != FALSE)) return;
    if (!sim && GetFocus() == h) SetFocus(GetNextDlgTabItem(principal(), h, FALSE));
    EnableWindow(h, sim);
}

// --- The drawing ----------------------------------------------------------------------------

static void por_texto(HDC dc, const std::wstring& t, RECT r, HFONT f, COLORREF c, UINT formato) {
    const HGDIOBJ antes = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    DrawTextW(dc, t.c_str(), -1, &r, formato);
    SelectObject(dc, antes);
}

static void borda(HDC dc, RECT r, COLORREF c, int grossura) {
    for (int i = 0; i < grossura; i++, InflateRect(&r, -1, -1)) FrameRect(dc, &r, pincel(c));
}

static int largura_do_texto(HDC dc, const std::wstring& t, HFONT f) {
    const HGDIOBJ antes = SelectObject(dc, f);
    SIZE s = {};
    GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &s);
    SelectObject(dc, antes);
    return s.cx;
}

int largura_da_aba(HWND h) {
    HDC dc = GetDC(h);
    const int l = largura_do_texto(dc, texto_de(h), g_tema.negrito);
    ReleaseDC(h, dc);
    return l + S(32);
}

int largura_do_botao(HWND h, int minima) {
    HDC dc = GetDC(h);
    const int l = largura_do_texto(dc, texto_de(h), (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    ReleaseDC(h, dc);
    return std::max(minima, sem_escala(l) + 26);
}

int largura_do_rotulo(HWND h) {
    HDC dc = GetDC(h);
    const int l = largura_do_texto(dc, texto_de(h), (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    ReleaseDC(h, dc);
    return sem_escala(l) + 2;
}

// The checkbox loses, on its sides, the little square and the gaps of desenhar_caixa.
int altura_do_texto(HWND h, int largura, int linha) {
    const int tira = da_classe(h, WC_BUTTONW) ? 31 : 0;
    HDC dc = GetDC(h);
    const HGDIOBJ antes = SelectObject(dc, (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    RECT r = {0, 0, S(largura - tira), 0}, uma = {};
    DrawTextW(dc, texto_de(h).c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    DrawTextW(dc, L"A", -1, &uma, DT_CALCRECT | DT_SINGLELINE);
    SelectObject(dc, antes);
    ReleaseDC(h, dc);
    const int alto = std::max(1L, uma.bottom), linhas = std::max(1, (int)((r.bottom + alto - 1) / alto));
    return linha + (linhas - 1) * sem_escala(alto);
}

// The name of the page and, after the separator, what is in progress on it, in the color of the tone.
static void desenhar_aba(HDC dc, RECT r, HWND h, bool quente) {
    const Cores& c = g_tema.cores;
    const bool escolhida = Button_GetCheck(h) == BST_CHECKED;
    FillRect(dc, &r, pincel(quente && !escolhida ? c.campo : c.painel));
    std::wstring nome = texto_de(h), resto;
    if (const size_t p = nome.find(SEPARADOR); p != std::wstring::npos) {
        resto = nome.substr(p);
        nome.resize(p);
    }
    const HFONT f = escolhida ? g_tema.negrito : g_tema.fonte;
    RECT t = {r.left + S(16), r.top, r.right, r.bottom};
    por_texto(dc, nome, t, f, escolhida ? c.texto : c.suave, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    t.left += largura_do_texto(dc, nome, f);
    por_texto(dc, resto, t, g_tema.fonte, cor((Tom)(GetWindowLongPtrW(h, GWLP_USERDATA) & TOM)), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (escolhida) {
        const RECT risco = {r.left, r.bottom - S(3), r.right, r.bottom};
        FillRect(dc, &risco, pincel(c.destaque));
    }
}

static void desenhar_caixa(HDC dc, RECT r, HWND h, bool ligada, bool quente) {
    const Cores& c = g_tema.cores;
    FillRect(dc, &r, pincel(c.fundo));
    const int lado = S(18);
    const RECT q = {r.left + S(3), r.top + S(3), r.left + S(3) + lado, r.top + S(3) + lado};
    if (marcada(h)) {
        FillRect(dc, &q, pincel(ligada ? c.destaque : c.apagado));
        por_texto(dc, L"", q, g_tema.simbolos, c.no_destaque, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        FillRect(dc, &q, pincel(c.campo));
        borda(dc, q, !ligada ? c.apagado : quente ? c.texto : c.borda, std::max(1, S(1)));
    }
    const RECT t = {q.right + S(8), r.top + S(2), r.right - S(2), r.bottom};
    por_texto(dc, texto_de(h), t, g_tema.fonte, ligada ? c.texto : c.apagado, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
}

static LRESULT desenhar_botao(const NMCUSTOMDRAW& d) {
    if (d.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    const HWND h = d.hdr.hwndFrom;
    const LONG_PTR estilo = GetWindowLongPtrW(h, GWL_STYLE);
    const bool aba = (estilo & BS_PUSHLIKE) != 0, caixinha = !aba && (estilo & BS_TYPEMASK) == BS_AUTOCHECKBOX;
    if (g_tema.contraste && !aba) return CDRF_DODEFAULT;  // the Windows one
    const Cores& c = g_tema.cores;
    const bool ligado = !(d.uItemState & CDIS_DISABLED), quente = (d.uItemState & CDIS_HOT) != 0,
               apertado = (d.uItemState & CDIS_SELECTED) != 0,
               primario = (GetWindowLongPtrW(h, GWLP_USERDATA) & PRIMARIO) && ligado;
    RECT r;
    GetClientRect(h, &r);
    if (aba) {
        desenhar_aba(d.hdc, r, h, quente);
    } else if (caixinha) {
        desenhar_caixa(d.hdc, r, h, ligado, quente);
    } else {
        FillRect(d.hdc, &r, pincel(primario ? c.destaque : apertado ? c.fundo : c.campo));
        const COLORREF b = !ligado ? c.apagado : quente || apertado ? c.texto : primario ? c.destaque : c.borda;
        borda(d.hdc, r, b, std::max(1, S(primario ? 2 : 1)));
        por_texto(d.hdc, texto_de(h), r, (HFONT)SendMessageW(h, WM_GETFONT, 0, 0), primario ? c.no_destaque : ligado ? c.texto : c.apagado,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    if (GetFocus() == h) {
        if (!aba && !caixinha) InflateRect(&r, -S(3), -S(3));
        borda(d.hdc, r, primario ? c.no_destaque : c.texto, S(2));
    }
    return CDRF_SKIPDEFAULT;
}

bool comum(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT& r) {
    const Cores& c = g_tema.cores;
    switch (msg) {
        case WM_NOTIFY: {
            const NMHDR* n = (const NMHDR*)lp;
            if (n->code != NM_CUSTOMDRAW || !da_classe(n->hwndFrom, WC_BUTTONW)) return false;
            r = desenhar_botao(*(const NMCUSTOMDRAW*)lp);
            return true;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLORBTN: {
            // A read-only text box also arrives as STATIC, and so does a checkbox, with high contrast.
            const bool texto = da_classe((HWND)lp, WC_STATICW);
            const LONG_PTR u = texto ? GetWindowLongPtrW((HWND)lp, GWLP_USERDATA) : 0;
            const bool campo = da_classe((HWND)lp, WC_EDITW) || msg == WM_CTLCOLORLISTBOX;
            const COLORREF f = campo ? c.campo : u & NO_PAINEL ? c.painel : c.fundo;
            SetBkColor((HDC)wp, f);
            SetTextColor((HDC)wp, u & APAGADO ? c.apagado : cor((Tom)(u & TOM)));
            r = (LRESULT)pincel(f);
            return true;
        }
        case WM_ERASEBKGND: {
            RECT q;
            GetClientRect(h, &q);
            FillRect((HDC)wp, &q, pincel(c.fundo));
            r = 1;
            return true;
        }
    }
    return false;
}

void contornar(HDC dc, HWND pai, HWND filho) {
    RECT r;
    GetWindowRect(filho, &r);
    MapWindowPoints(nullptr, pai, (POINT*)&r, 2);
    const int b = std::max(1, S(1));
    InflateRect(&r, b, b);
    borda(dc, r, GetFocus() == filho ? g_tema.cores.texto : g_tema.cores.borda, b);
}

// --- The action strip -----------------------------------------------------------------------

void Faixa::criar(HWND pai) {
    estado = rotulo(pai, L"", Tom::NORMAL, true);
    SendMessageW(estado, WM_SETFONT, (WPARAM)g_tema.negrito, FALSE);
    medidas = rotulo(pai, L"", Tom::SUAVE, true);
    detalhe = rotulo(pai, L"", Tom::SUAVE, true);
}

void Faixa::dispor(int topo, int livre) {
    por(estado, 16, topo + 14, livre - 32, 22);
    por(medidas, 16, topo + 39, livre - 32, 20);
    por(detalhe, 16, topo + 61, livre - 32, 20);
}

void Faixa::mostrar(Tom t, const std::wstring& texto) {
    tom = t;
    escrever(estado, texto, t);
}

void Faixa::pintar(HDC dc, HWND pai) const {
    RECT r;
    GetClientRect(pai, &r);
    r.top = std::max(r.top, r.bottom - (LONG)S(ALTURA));
    FillRect(dc, &r, pincel(g_tema.cores.painel));
}

// --- Text -----------------------------------------------------------------------------------

std::wstring capitalizar(std::wstring s) {
    if (!s.empty()) CharUpperBuffW(s.data(), 1);
    return s;
}

std::wstring numero(double v, int casas) {
    std::string s = formatar("%.*f", casas, v);
    for (char& c : s)
        if (c == '.') c = idioma::atual().decimal;
    return larga(s);
}

std::wstring tamanho(int w, int h) { return std::to_wstring(w) + L" × " + std::to_wstring(h); }

}  // namespace janela
