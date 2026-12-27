// page_vtx.cpp: the page that sends an entire screen or the window of a program to the goggles, through PC
// Display or PC Sim on Tinkerglass, or PC Sim on Visor, with the preview of how it lands in the 1920 x 1080
// frame, and the transmit button. The source can be switched with the transmission on, without dropping the connection. With
// the option checked, the Windows taskbar stays hidden (its "automatically hide") while an entire screen goes
// to the goggles, and goes back to how it was on stopping. Two other options take to the goggles the mouse
// pointer and the stats, in the corner, in the chosen size and color, also with the transmission on. The engine
// is vtx.h, the same as that of the command line.

#include "window.h"
#include "vtx.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdi32.lib")

namespace pagina_vtx {

using namespace janela;

const wchar_t* CLASSE = L"goggles-utils.vtx";

enum : int {
    ID_LISTA = 300,
    ID_ATUALIZAR,
    ID_DESTINO,
    ID_FPS,
    ID_MBPS,
    ID_CONTEUDO,
    ID_CURSOR,
    ID_MEDIDAS_OCULOS,
    ID_TAMANHO_MEDIDAS,
    ID_COR_MEDIDAS,
    ID_BARRA,
    ID_ENERGIA,
    ID_TRANSMITIR,
};
constexpr UINT WM_APP_AVISO = WM_APP + 1, WM_APP_MEDIDAS = WM_APP + 2, WM_APP_PAROU = WM_APP + 3;
constexpr UINT_PTR TIMER_PREVIA = 1;
const auto& MBPS = TAXAS_OPCOES;
// The size and the color of the stats on the goggles, in frame pixels and as 0xRRGGBB.
constexpr int TAMANHOS[] = {20, 24, 28, 32, 40, 48, 64};
struct CorNomeada {
    const wchar_t* nome;
    uint32_t rgb;
};
constexpr CorNomeada CORES[] = {{N_(L"White"), 0xffffff}, {N_(L"Yellow"), 0xffff00}, {N_(L"Green"), 0x00ff00}, {N_(L"Cyan"), 0x00ffff},
                                {N_(L"Orange"), 0xff9900}, {N_(L"Magenta"), 0xff00ff}, {N_(L"Red"), 0xff3333}};

// In the order of Destino::Tipo. They start with the goggles, which is what the person knows: PC Sim alone would not
// tell the two mods apart.
const wchar_t* TARGETS[] = {L"Goggles 3: Tinkerglass (PC Display)", L"Goggles N3: Tinkerglass (PC Sim)", L"Goggles 3: Visor (PC Sim)"};

struct Item {  // a row of the list
    Fonte::Tipo tipo;
    int monitor;
    HWND janela;
    std::wstring nome, detalhe;
    int largura, altura;
    bool minimizada, principal;
};

enum class Situacao { PARADO, TRANSMITINDO, PARANDO };

struct App {
    HWND pagina = nullptr, lista = nullptr, atualizar = nullptr, r_destino = nullptr, destino = nullptr, fps = nullptr, mbps = nullptr, conteudo = nullptr,
         cursor = nullptr, medidas_oculos = nullptr, tamanho_medidas = nullptr, cor_medidas = nullptr, barra = nullptr,
         energia = nullptr, transmitir = nullptr, encaixe = nullptr, r_fonte = nullptr, r_previa = nullptr, r_fps = nullptr,
         r_mbps = nullptr, r_tamanho = nullptr, r_cor = nullptr;
    Faixa faixa;
    std::vector<Item> itens;
    bool preenchendo = false, primeira_lista = true;
    HTHUMBNAIL miniatura = nullptr;
    HWND miniatura_de = nullptr;
    RECT previa = {};
    std::unique_ptr<Envio> envio;
    std::thread motor;
    Situacao situacao = Situacao::PARADO;
    Fonte fonte_atual;  // the one going to the goggles
    Destino prova;  // --target with a test receiver, while it is the chosen one
    std::wstring fonte_pedida;  // --source, on opening
    Par par;                    // the chosen frame rate and bitrate
    EncoderChoice encoder = EncoderChoice::AUTO;
    bool experimental = false;  // whether the encoder that goes with the card, or the last one used, is the experimental one
    double registrado = 0;      // when the stats last went to the log
} g;

// --- The taskbar ----------------------------------------------------------------------------

// The taskbar hides itself (the "automatically hide" of Windows) while an entire screen goes to the goggles,
// and goes back to how it was on stopping. The previous state stays in the registry until then, so that an app
// that crashed midway restores it when it opens again.
UINT barra_estado() {
    APPBARDATA a = {sizeof a};
    a.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
    return (UINT)SHAppBarMessage(ABM_GETSTATE, &a);
}

void barra_definir(UINT estado) {
    APPBARDATA a = {sizeof a};
    a.hWnd = FindWindowW(L"Shell_TrayWnd", nullptr);
    a.lParam = (LPARAM)estado;
    SHAppBarMessage(ABM_SETSTATE, &a);
}

void barra_ocultar() {
    DWORD antes;
    if (tem_dword(L"BarraAntes", antes)) return;  // already hidden by the app
    const UINT st = barra_estado();
    if (st & ABS_AUTOHIDE) return;  // already hides itself, by the user's choice
    gravar_dword(L"BarraAntes", st);
    barra_definir(st | ABS_AUTOHIDE);
}

void barra_restaurar() {
    DWORD antes;
    if (!tem_dword(L"BarraAntes", antes)) return;
    barra_definir(antes);
    apagar_ajuste(L"BarraAntes");
}

void ajustar_barra() {
    const bool ocultar = g.situacao == Situacao::TRANSMITINDO && marcada(g.barra) &&
                         g.fonte_atual.tipo == Fonte::TELA;
    if (ocultar)
        barra_ocultar();
    else
        barra_restaurar();
}

// --- The list of sources and the preview ----------------------------------------------------

bool so_conteudo() { return marcada(g.conteudo); }
bool com_cursor() { return marcada(g.cursor); }
bool com_medidas_oculos() { return marcada(g.medidas_oculos); }
int tamanho_medidas() { return TAMANHOS[std::max(0, ComboBox_GetCurSel(g.tamanho_medidas))]; }
uint32_t cor_medidas() { return CORES[std::max(0, ComboBox_GetCurSel(g.cor_medidas))].rgb; }

// The size and the color can only be chosen with the stats on the goggles checked.
void habilitar_estilo_medidas() {
    const bool sim = com_medidas_oculos();
    for (HWND h : {g.r_tamanho, g.tamanho_medidas, g.r_cor, g.cor_medidas}) habilitar(h, sim);
}

int indice_selecionado() {
    const int i = ListView_GetNextItem(g.lista, -1, LVNI_SELECTED);
    return i >= 0 && i < (int)g.itens.size() ? i : -1;
}

Item* selecionado() {
    const int i = indice_selecionado();
    return i < 0 ? nullptr : &g.itens[i];
}

Fonte fonte_do_item(const Item& it) {
    Fonte f;
    f.tipo = it.tipo;
    f.monitor = it.monitor;
    f.janela = it.janela;
    f.so_conteudo = so_conteudo();
    return f;
}

bool mesma_fonte(const Fonte& a, const Fonte& b) {
    if (a.tipo != b.tipo) return false;
    if (a.tipo == Fonte::TELA) return a.monitor == b.monitor;
    if (a.tipo == Fonte::JANELA) return a.janela == b.janela && a.so_conteudo == b.so_conteudo;
    return true;
}

std::wstring texto_tamanho(const Item& it) {
    if (it.minimizada) return tr(L"minimized");
    return it.largura > 0 && it.altura > 0 ? tamanho(it.largura, it.altura) : L"";
}

HICON icone_da_janela(HWND h) {
    DWORD_PTR r = 0;
    for (WPARAM tipo : {(WPARAM)ICON_SMALL2, (WPARAM)ICON_SMALL, (WPARAM)ICON_BIG})
        if (SendMessageTimeoutW(h, WM_GETICON, tipo, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 50, &r) && r) return (HICON)r;
    if (HICON c = (HICON)GetClassLongPtrW(h, GCLP_HICONSM)) return c;
    if (HICON c = (HICON)GetClassLongPtrW(h, GCLP_HICON)) return c;
    return LoadIconW(nullptr, IDI_APPLICATION);
}

// The thumbnail belongs to the app window, and not to the page: Windows only puts it on a top-level window.
RECT na_janela(RECT r) {
    MapWindowPoints(g.pagina, principal(), (POINT*)&r, 2);
    return r;
}

RECT na_previa(RECT q) {
    const int pw = g.previa.right - g.previa.left, ph = g.previa.bottom - g.previa.top;
    return {g.previa.left + MulDiv(q.left, pw, LARGURA), g.previa.top + MulDiv(q.top, ph, ALTURA),
            g.previa.left + MulDiv(q.right, pw, LARGURA), g.previa.top + MulDiv(q.bottom, ph, ALTURA)};
}

void atualizar_previa() {
    const Item* it = selecionado();
    const bool visivel = area_visivel(Area::VTX);
    HWND alvo = visivel && it && it->tipo == Fonte::JANELA && IsWindow(it->janela) ? it->janela : nullptr;
    if (alvo != g.miniatura_de) {
        if (g.miniatura) DwmUnregisterThumbnail(g.miniatura);
        g.miniatura = nullptr;
        g.miniatura_de = nullptr;
        if (alvo && SUCCEEDED(DwmRegisterThumbnail(principal(), alvo, &g.miniatura))) g.miniatura_de = alvo;
    }
    if (g.miniatura) {
        DWM_THUMBNAIL_PROPERTIES p = {};
        p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_SOURCECLIENTAREAONLY | DWM_TNP_OPACITY;
        p.rcDestination = na_janela(na_previa(encaixe(it->largura, it->altura)));
        p.fVisible = !it->minimizada && it->largura > 0 && it->altura > 0;
        p.fSourceClientAreaOnly = so_conteudo();
        p.opacity = 255;
        DwmUpdateThumbnailProperties(g.miniatura, &p);
    }
    std::wstring t;
    if (it && it->minimizada)
        t = tr(L"The window is minimized: restore it to send it to the goggles.");
    else if (it && it->largura > 0)
        t = capitalizar(larga(descrever_encaixe(it->largura, it->altura)));
    escrever(g.encaixe, t);
    InvalidateRect(g.pagina, &g.previa, FALSE);
}

void pintar_previa(HDC dc) {
    FillRect(dc, &g.previa, (HBRUSH)GetStockObject(BLACK_BRUSH));
    const Item* it = selecionado();
    HGDIOBJ antes = SelectObject(dc, fonte());
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(170, 170, 170));
    RECT r = g.previa;
    // In the middle, with as many lines as it takes: the preview shrinks with the window.
    auto recado = [&](const wchar_t* t) {
        RECT m = r;
        DrawTextW(dc, t, -1, &m, DT_CALCRECT | DT_WORDBREAK);
        r.top += std::max(0L, (r.bottom - m.bottom) / 2);
        DrawTextW(dc, t, -1, &r, DT_CENTER | DT_WORDBREAK);
    };
    if (!it) {
        recado(tr(L"Choose a screen or a window"));
    } else if (it->tipo == Fonte::TELA) {
        r = na_previa(encaixe(it->largura, it->altura));
        HBRUSH cinza = CreateSolidBrush(RGB(48, 56, 68));
        FillRect(dc, &r, cinza);
        DeleteObject(cinza);
        SetTextColor(dc, RGB(235, 235, 235));
        const std::wstring t = larga(formatar(tr("Screen %d"), it->monitor + 1)) + L" · " + tamanho(it->largura, it->altura);
        DrawTextW(dc, t.c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    } else if (it->minimizada || !g.miniatura) {
        recado(it->minimizada ? tr(L"Minimized window") : tr(L"No preview of this window"));
    }
    SelectObject(dc, antes);
}

// In the dark theme, the selected row and the names of the groups are painted here: Windows would make the
// selected one white, and the group dark blue.
LRESULT pintar_lista(NMLVCUSTOMDRAW& d) {
    if (alto_contraste()) return CDRF_DODEFAULT;
    const HDC dc = d.nmcd.hdc;
    if (d.dwItemType != LVCDI_GROUP) {
        if (d.nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
        const int i = (int)d.nmcd.dwItemSpec;
        if (d.nmcd.dwDrawStage != CDDS_ITEMPREPAINT || !(ListView_GetItemState(g.lista, i, LVIS_SELECTED) & LVIS_SELECTED)) return CDRF_DODEFAULT;
        RECT linha;
        ListView_GetItemRect(g.lista, i, &linha, LVIR_BOUNDS);
        FillRect(dc, &linha, pincel(cores().escolhida));
        linha.right = linha.left + S(3);
        FillRect(dc, &linha, pincel(cores().destaque));
        d.clrText = cores().texto;
        d.clrTextBk = cores().escolhida;
        d.nmcd.uItemState &= ~(UINT)(CDIS_SELECTED | CDIS_FOCUS);
        return CDRF_NEWFONT;
    }
    if (d.nmcd.dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
    RECT q = d.rcText;
    q.left += S(6);
    LVGROUP gr = {sizeof gr};
    wchar_t nome[64] = {};
    gr.mask = LVGF_HEADER;
    gr.pszHeader = nome;
    gr.cchHeader = (int)std::size(nome);
    ListView_GetGroupInfo(g.lista, (int)d.nmcd.dwItemSpec, &gr);
    FillRect(dc, &d.nmcd.rc, pincel(cores().campo));
    const HGDIOBJ antes = SelectObject(dc, negrito());
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, cores().suave);
    DrawTextW(dc, nome, -1, &q, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, antes);
    return CDRF_SKIPDEFAULT;
}

// Selects the source requested as screen:N, program:NAME.exe or window:TEXT; without it, the main screen, if
// requested. The names in Portuguese also work: they are the ones that the "Fonte" setting stores.
bool escolher_por_texto(const std::wstring& pedido, bool principal_se_faltar) {
    int achado = -1;
    const std::wstring p = minusculas(pedido);
    auto depois_de = [&](std::wstring_view nome, std::wstring_view em_portugues) -> const wchar_t* {
        for (const std::wstring_view n : {nome, em_portugues})
            if (p.rfind(n, 0) == 0) return p.c_str() + n.size();
        return nullptr;
    };
    const wchar_t *tela = depois_de(L"screen:", L"tela:"), *programa = depois_de(L"program:", L"programa:"),
                  *titulo = depois_de(L"window:", L"janela:");
    for (size_t i = 0; i < g.itens.size() && achado < 0; i++) {
        const Item& it = g.itens[i];
        if (tela && it.tipo == Fonte::TELA && it.monitor == _wtoi(tela)) achado = (int)i;
        if (programa && it.tipo == Fonte::JANELA && minusculas(it.detalhe) == programa) achado = (int)i;
        if (titulo && it.tipo == Fonte::JANELA && minusculas(it.nome).find(titulo) != std::wstring::npos) achado = (int)i;
    }
    if (achado < 0 && principal_se_faltar)
        for (size_t i = 0; i < g.itens.size() && achado < 0; i++)
            if (g.itens[i].principal) achado = (int)i;
    if (achado < 0) return false;
    ListView_SetItemState(g.lista, achado, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(g.lista, achado, FALSE);
    return true;
}

void atualizar_lista() {
    Fonte::Tipo tipo = Fonte::NENHUMA;
    int monitor = -1;
    HWND janela = nullptr;
    if (const Item* it = selecionado()) {
        tipo = it->tipo;
        monitor = it->monitor;
        janela = it->janela;
    }
    g.preenchendo = true;
    g.itens.clear();
    std::wstring placa;
    std::vector<Monitor> ms;
    listar_monitores(placa, ms);
    for (size_t i = 0; i < ms.size(); i++) {
        const Monitor& m = ms[i];
        const int n = (int)i + 1;
        g.itens.push_back({Fonte::TELA, (int)i, nullptr,
                           larga(m.nome.empty() ? formatar(tr("Screen %d"), n) : formatar(tr("Screen %d: %s"), n, utf8(m.nome).c_str())),
                           larga(formatar(m.principal ? tr("%d Hz, main") : "%d Hz", m.hz)),  // i18n: the main screen
                           (int)(m.area.right - m.area.left), (int)(m.area.bottom - m.area.top), false, m.principal});
    }
    for (const JanelaVisivel& j : listar_janelas(so_conteudo(), principal()))
        g.itens.push_back({Fonte::JANELA, -1, j.h, j.titulo, j.programa, j.largura, j.altura, j.minimizada, false});

    const int lado = GetSystemMetricsForDpi(SM_CXSMICON, dpi());
    HIMAGELIST novas = ImageList_Create(lado, lado, ILC_COLOR32 | ILC_MASK, (int)g.itens.size() + 1, 4);
    int icone_tela = I_IMAGENONE;
    SHSTOCKICONINFO si = {sizeof si};
    if (SUCCEEDED(SHGetStockIconInfo(SIID_DESKTOPPC, SHGSI_ICON | SHGSI_SMALLICON, &si))) {
        icone_tela = ImageList_AddIcon(novas, si.hIcon);
        DestroyIcon(si.hIcon);
    }
    SendMessageW(g.lista, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g.lista);
    HIMAGELIST velhas = ListView_SetImageList(g.lista, novas, LVSIL_SMALL);
    if (velhas) ImageList_Destroy(velhas);
    for (size_t i = 0; i < g.itens.size(); i++) {
        Item& it = g.itens[i];
        LVITEMW li = {};
        li.mask = LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE | LVIF_GROUPID;
        li.iItem = (int)i;
        li.pszText = it.nome.data();
        li.lParam = (LPARAM)i;
        li.iImage = it.tipo == Fonte::TELA ? icone_tela : ImageList_AddIcon(novas, icone_da_janela(it.janela));
        li.iGroupId = it.tipo == Fonte::TELA ? 1 : 2;
        ListView_InsertItem(g.lista, &li);
        ListView_SetItemText(g.lista, (int)i, 1, it.detalhe.data());
        std::wstring t = texto_tamanho(it);
        ListView_SetItemText(g.lista, (int)i, 2, t.data());
    }
    int sel = -1;
    for (size_t i = 0; i < g.itens.size() && sel < 0; i++) {
        const Item& it = g.itens[i];
        if (it.tipo == tipo && (tipo == Fonte::TELA ? it.monitor == monitor : it.janela == janela)) sel = (int)i;
    }
    if (sel >= 0) {
        ListView_SetItemState(g.lista, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(g.lista, sel, FALSE);
    } else if (g.primeira_lista) {
        escolher_por_texto(g.fonte_pedida.empty() ? ler_texto(L"Fonte") : g.fonte_pedida, true);
    }
    g.primeira_lista = false;
    SendMessageW(g.lista, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g.lista, nullptr, TRUE);
    g.preenchendo = false;
    atualizar_previa();
}

// The size of the selected window changes without notice; the preview checks it every half second.
void conferir_selecionado() {
    const int i = indice_selecionado();
    if (i < 0 || g.itens[i].tipo != Fonte::JANELA) return;
    Item& it = g.itens[i];
    if (!IsWindow(it.janela)) {
        atualizar_lista();
        return;
    }
    const bool minimizada = IsIconic(it.janela) != FALSE;
    int w = it.largura, h = it.altura;
    RECT a;
    if (!minimizada && area_da_janela(it.janela, so_conteudo(), a)) {
        w = a.right - a.left;
        h = a.bottom - a.top;
    }
    if (minimizada == it.minimizada && w == it.largura && h == it.altura) return;
    it.minimizada = minimizada;
    it.largura = w;
    it.altura = h;
    std::wstring t = texto_tamanho(it);
    ListView_SetItemText(g.lista, i, 2, t.data());
    atualizar_previa();
}

// --- State and controls ---------------------------------------------------------------------

void atualizar_controles() {
    const bool parado = g.situacao == Situacao::PARADO;
    // i18n: shown on a button, keep it short
    escrever(g.transmitir, parado ? tr(L"Transmit") : g.situacao == Situacao::TRANSMITINDO ? tr(L"Stop") : tr(L"Stopping…"));
    habilitar(g.transmitir, g.situacao != Situacao::PARANDO);
    for (HWND h : {g.r_destino, g.destino, g.r_fps, g.fps, g.r_mbps, g.mbps}) habilitar(h, parado);
    habilitar(g.energia, parado && energia_atual() != -2);
}

Destino destino() {
    Destino d;
    d.tipo = (Destino::Tipo)std::max(0, ComboBox_GetCurSel(g.destino));
    return d.tipo == g.prova.tipo && !g.prova.host.empty() ? g.prova : d;
}

const wchar_t* instruction(Destino::Tipo target) {
    switch (target) {
        case Destino::VISOR:
            // i18n: a single line, best under 105 characters; Transmit is the button
            return tr(L"On the goggles, open More > PC Sim. Here, choose what to send and click Transmit.");
        case Destino::TINKERGLASS_N3:
            // i18n: a single line, best under 105 characters; Transmit is the button; tinkerglass is a row of the goggles menu
            return tr(L"On the goggles, in the tinkerglass row, open Mods > PC Sim N3 > Open. Here, click Transmit.");
        default:
            // i18n: a single line, best under 105 characters; Transmit is the button
            return tr(L"Connect the goggles over USB and click Transmit: PC Display opens on them by itself, no network needed.");
    }
}

// With the transmission stopped, what is left to do, which depends on the target.
void mostrar_instrucao() {
    if (g.situacao == Situacao::PARADO) escrever(g.faixa.medidas, instruction(destino().tipo));
}

// Also with the transmission stopped: whoever uses the experimental encoder can say how it went.
void show_experimental_notice() {
    if (g.experimental && g.situacao == Situacao::PARADO) escrever(g.faixa.detalhe, larga(experimental_notice()));
}

int indice_de(const int* lista, size_t n, int valor, int padrao) {
    for (size_t i = 0; i < n; i++)
        if (lista[i] == valor) return (int)i;
    return padrao;
}

// The nearest value in the list, and the highest on a tie: a saved value that the list no longer has, like the
// 15 and 25 Mb/s of 0.2, goes to its neighbor.
int mais_perto(const int* lista, size_t n, int valor) {
    size_t melhor = 0;
    for (size_t i = 1; i < n; i++)
        if (std::abs(lista[i] - valor) <= std::abs(lista[melhor] - valor)) melhor = i;
    return lista[melhor];
}

// The settings with the frame rate and the bitrate. The N3 has its own, so that going to it and back leaves the
// ones of the Goggles 3 as they were.
struct RateSettings {
    const wchar_t *fps, *mbps;
};

RateSettings rate_settings() {
    if (destino().tipo == Destino::TINKERGLASS_N3) return {L"FpsN3", L"MbpsN3"};
    return {L"Fps", L"Mbps"};
}

// The list only has the frame rates that the target takes, in the order of its frame_rates().
int chosen_fps() { return destino().frame_rates().begin()[std::max(0, ComboBox_GetCurSel(g.fps))]; }

void salvar_ajustes() {
    gravar_texto(L"Destino", larga(destino().id()));
    const RateSettings rates = rate_settings();
    gravar_dword(rates.fps, (DWORD)chosen_fps());
    gravar_dword(rates.mbps, (DWORD)MBPS[std::max(0, ComboBox_GetCurSel(g.mbps))]);
    gravar_dword(L"SoConteudo", so_conteudo() ? 1 : 0);
    gravar_dword(L"Cursor", com_cursor() ? 1 : 0);
    gravar_dword(L"MedidasNosOculos", com_medidas_oculos() ? 1 : 0);
    gravar_dword(L"TamanhoMedidas", (DWORD)tamanho_medidas());
    gravar_dword(L"CorMedidas", (DWORD)cor_medidas());
    gravar_dword(L"OcultarBarra", marcada(g.barra) ? 1 : 0);
    if (const Item* it = selecionado())
        gravar_texto(L"Fonte", it->tipo == Fonte::TELA ? L"tela:" + std::to_wstring(it->monitor) : L"programa:" + it->detalhe);
}

void mostrar_par() {
    ComboBox_SetCurSel(g.fps, indice_de(g.par.rates.begin(), g.par.rates.size(), g.par.fps, 0));
    ComboBox_SetCurSel(g.mbps, indice_de(MBPS, std::size(MBPS), g.par.mbps, 0));
}

// What depends on the target: the frame rates offered, the pair saved for it and what is left to do.
void show_target() {
    const FrameRates& rates = destino().frame_rates();
    ComboBox_ResetContent(g.fps);
    for (int v : rates) ComboBox_AddString(g.fps, std::to_wstring(v).c_str());
    const RateSettings saved = rate_settings();
    const int fps = mais_perto(rates.begin(), rates.size(), (int)ler_dword(saved.fps, (DWORD)rates.best));
    g.par = Par::de(fps, mais_perto(MBPS, std::size(MBPS), (int)ler_dword(saved.mbps, (DWORD)taxa_indicada(fps))), rates);
    mostrar_par();
    mostrar_instrucao();
}

// What the person chose in one of the two adjusts the other, through Par, from vtx.h. ComboBox_SetCurSel does
// not send CBN_SELCHANGE, so the one that was adjusted does not adjust the other back.
void ao_trocar_taxa(int id) {
    if (id == ID_FPS)
        g.par = g.par.com_quadros(chosen_fps());
    else
        g.par = g.par.com_taxa(MBPS[std::max(0, ComboBox_GetCurSel(g.mbps))]);
    mostrar_par();
    salvar_ajustes();
}

void ler_energia() {
    const int64_t v = energia_atual();
    // i18n: a checkbox, best under 45 characters
    if (v == -2) SetWindowTextW(g.energia, tr(L"Card at maximum performance (no NVIDIA driver)"));
    Button_SetCheck(g.energia, v == nvapi::PREFER_MAX ? BST_CHECKED : BST_UNCHECKED);
}

void ao_energia() {
    const bool ligar = Button_GetCheck(g.energia) == BST_CHECKED;
    const std::string erro = energia_gravar(ligar);
    if (!erro.empty())
        g.faixa.mostrar(Tom::RUIM, capitalizar(larga(erro)));
    else
        g.faixa.mostrar(Tom::NORMAL, ligar ? tr(L"Goggles Utils profile saved in the NVIDIA driver: the card stays at maximum performance while it runs.")
                                          : tr(L"Goggles Utils profile removed from the NVIDIA driver."));
    ler_energia();
}

// What is said in the bottom strip and in the tab of the page, with the transmission on.
void mostrar_andamento(Tom tom, const std::wstring& texto) {
    g.faixa.mostrar(tom, texto);
    if (g.situacao != Situacao::PARADO) atividade(Area::VTX, tom == Tom::BOM ? tr(L"transmitting") : tr(L"looking for the goggles"), tom);
}

void iniciar() {
    if (g.situacao != Situacao::PARADO) return;
    const Item* it = selecionado();
    if (!it) {
        g.faixa.mostrar(Tom::RUIM, tr(L"Choose a screen or a window from the list."));
        return;
    }
    if (it->tipo == Fonte::JANELA && !IsWindow(it->janela)) {
        g.faixa.mostrar(Tom::RUIM, tr(L"The chosen window no longer exists."));
        atualizar_lista();
        return;
    }
    salvar_ajustes();
    g.fonte_atual = fonte_do_item(*it);
    auto e = std::make_unique<Envio>();
    e->o.fps = chosen_fps();
    e->o.mbps = MBPS[std::max(0, ComboBox_GetCurSel(g.mbps))];
    e->o.destino = destino();
    e->o.encoder = g.encoder;
    e->o.periodo_medidas = 1;
    e->mostrar_cursor = com_cursor();
    e->mostrar_medidas = com_medidas_oculos();
    e->tamanho_medidas = tamanho_medidas();
    e->cor_medidas = cor_medidas();
    const HWND h = g.pagina;
    e->avisar = [h](Evento ev, const std::string& s) {
        registrar("vtx", s);
        PostMessageW(h, WM_APP_AVISO, (WPARAM)ev, (LPARAM) new std::string(s));
    };
    e->medir = [h](const Medidas& m) { PostMessageW(h, WM_APP_MEDIDAS, 0, (LPARAM) new Medidas(m)); };
    Envio* p = e.get();
    const Fonte f = g.fonte_atual;
    g.envio = std::move(e);
    g.situacao = Situacao::TRANSMITINDO;
    g.motor = std::thread([p, f, h] {
        const int r = p->rodar(f);
        PostMessageW(h, WM_APP_PAROU, (WPARAM)r, 0);
    });
    registrar("vtx", formatar(tr("transmitting to %s: %d fps, %.0f Mb/s"), g.envio->o.destino.nome(), g.envio->o.fps, g.envio->o.mbps));
    mostrar_andamento(Tom::ESPERA, tr(L"Looking for the goggles…"));
    escrever(g.faixa.medidas, L"");
    escrever(g.faixa.detalhe, L"");
    atualizar_controles();
    ajustar_barra();
}

void parar() {
    if (g.situacao != Situacao::TRANSMITINDO) return;
    g.envio->parar = true;
    g.situacao = Situacao::PARANDO;
    atualizar_controles();
    ajustar_barra();
}

// Stops and waits for the engine, to close the app or end the session.
void parar_e_esperar() {
    if (g.envio) g.envio->parar = true;
    if (g.motor.joinable()) g.motor.join();
    g.envio.reset();
    g.situacao = Situacao::PARADO;
    ajustar_barra();
}

void ao_selecionar() {
    if (g.preenchendo) return;
    atualizar_previa();
    const Item* it = selecionado();
    if (g.situacao != Situacao::TRANSMITINDO || !it) return;
    const Fonte f = fonte_do_item(*it);
    if (mesma_fonte(f, g.fonte_atual)) return;
    g.fonte_atual = f;
    g.envio->trocar(f);
    ajustar_barra();
}

// The pointer and the stats on the goggles, with their size and color, take effect with the transmission on,
// from the next frame.
void ao_mostrar_nos_oculos() {
    habilitar_estilo_medidas();
    salvar_ajustes();
    if (g.situacao != Situacao::TRANSMITINDO) return;
    g.envio->mostrar_cursor = com_cursor();
    g.envio->mostrar_medidas = com_medidas_oculos();
    g.envio->tamanho_medidas = tamanho_medidas();
    g.envio->cor_medidas = cor_medidas();
}

void ao_conteudo() {
    atualizar_lista();
    if (g.situacao == Situacao::TRANSMITINDO && g.fonte_atual.tipo == Fonte::JANELA) {
        g.fonte_atual.so_conteudo = so_conteudo();
        g.envio->trocar(g.fonte_atual);
    }
}

// --- The window -----------------------------------------------------------------------------

// The size of a text at the given width, with as many lines as it takes, in pixels at 96 DPI.
SIZE medir(const std::wstring& texto, int largura) {
    HDC dc = GetDC(g.pagina);
    const HGDIOBJ antes = SelectObject(dc, fonte());
    RECT r = {0, 0, S(largura), 0};
    DrawTextW(dc, texto.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, antes);
    ReleaseDC(g.pagina, dc);
    return {sem_escala(r.right), sem_escala(r.bottom)};
}

std::wstring texto_indo(const std::string& encaixe) { return larga(formatar(tr("Going to the goggles: %s"), encaixe.c_str())); }

// The list grows with the window; on the right, the options, in a column of fixed width, with the preview on
// top, which shrinks when there is not enough height. In some languages, a checkbox needs two lines, and the
// fit, three.
void dispor(int largura, int altura) {
    constexpr int COLUNA = 340;
    const int l = sem_escala(largura), topo = sem_escala(altura) - Faixa::ALTURA, x = l - 16 - COLUNA;
    // The fit has the height of the longest text, so that the column does not move when it changes.
    const int encaixe = std::max(40, (int)medir(texto_indo(descrever_encaixe(3440, 1440)), COLUNA).cy + 2);
    auto da_caixa = [](HWND h) { return altura_do_texto(h, COLUNA + 3, 24); };
    int abaixo = encaixe + 170;  // from the text of the fit to the last checkbox
    for (HWND h : {g.conteudo, g.cursor, g.medidas_oculos, g.barra, g.energia}) abaixo += da_caixa(h);
    por(g.r_fonte, 16, 12, 300, 20);
    por(g.lista, 17, 37, x - 34, topo - 37 - 54);
    por(g.atualizar, 16, topo - 42, largura_do_botao(g.atualizar, 150), 30);
    por(g.r_previa, x, 12, COLUNA, 20);
    const int pa = std::max(60, std::min(COLUNA * 9 / 16, topo - 36 - abaixo)), pl = pa * 16 / 9;
    g.previa = {S(x), S(36), S(x) + S(pl), S(36) + S(pl) * 9 / 16};
    int y = 36 + pa + 6;
    por(g.encaixe, x, y, COLUNA, encaixe);
    y += encaixe + 4;
    por(g.r_destino, x, y + 4, 90, 20);
    por(g.destino, x + COLUNA - 246, y, 246, 300);
    y += 34;
    por(g.r_fps, x, y + 4, 180, 20);
    por(g.fps, x + COLUNA - 120, y, 120, 300);
    y += 34;
    por(g.r_mbps, x, y + 4, 180, 20);
    por(g.mbps, x + COLUNA - 120, y, 120, 300);
    y += 34;
    for (HWND h : {g.conteudo, g.cursor, g.medidas_oculos}) por(h, x - 3, y, COLUNA + 3, da_caixa(h)), y += da_caixa(h) + 1;
    // The list of sizes gives way to the one of colors, down to what "64 px" needs, with the arrow and the padding.
    int maior_cor = 0;
    for (const CorNomeada& c : CORES) maior_cor = std::max(maior_cor, (int)medir(tr(c.nome), COLUNA).cx + 30);
    const int r_tamanho = std::max(62, largura_do_rotulo(g.r_tamanho)), r_cor = std::max(30, largura_do_rotulo(g.r_cor)),
              listas = COLUNA - 26 - r_tamanho - 2 - 16 - r_cor - 4, l_tamanho = std::clamp(listas - maior_cor, 64, 84);
    int xi = x + 26;
    por(g.r_tamanho, xi, y + 6, r_tamanho, 20);
    por(g.tamanho_medidas, xi += r_tamanho + 2, y + 2, l_tamanho, 300);
    por(g.r_cor, xi += l_tamanho + 16, y + 6, r_cor, 20);
    por(g.cor_medidas, xi += r_cor + 4, y + 2, listas - l_tamanho, 300);
    y += 34;
    for (HWND h : {g.barra, g.energia}) por(h, x - 3, y, COLUNA + 3, da_caixa(h)), y += da_caixa(h) + 1;
    const int botao = largura_do_botao(g.transmitir, 160);
    por(g.transmitir, l - 16 - botao, topo + 24, botao, 48);
    g.faixa.dispor(topo, l - 16 - botao);
    const int medida = std::max(S(110), ListView_GetStringWidth(g.lista, tr(L"minimized")) + S(14)),
              nome = S(x - 34) - S(150) - medida - GetSystemMetricsForDpi(SM_CXVSCROLL, dpi());
    ListView_SetColumnWidth(g.lista, 0, nome);
    ListView_SetColumnWidth(g.lista, 1, S(150));
    ListView_SetColumnWidth(g.lista, 2, medida);
    InvalidateRect(g.pagina, nullptr, TRUE);
    atualizar_previa();
}

void criar_controles() {
    // The order of creation is the Tab order.
    const HWND h = g.pagina;
    g.r_fonte = rotulo(h, tr(L"What to transmit"));
    // No header: the name, the detail and the size are clear on their own, and the groups say what is what.
    g.lista = controle(h, WC_LISTVIEWW, tr(L"What to transmit"), LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER | WS_TABSTOP,
                       ID_LISTA);
    ListView_SetExtendedListViewStyle(g.lista, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    for (int i = 0; i < 3; i++) {
        LVCOLUMNW c = {};
        c.mask = LVCF_WIDTH | LVCF_FMT;
        c.fmt = i == 2 ? LVCFMT_RIGHT : LVCFMT_LEFT;
        c.cx = 100;
        ListView_InsertColumn(g.lista, i, &c);
    }
    ListView_EnableGroupView(g.lista, TRUE);
    // i18n: the two groups of a list; Windows are those of the open programs
    const wchar_t* grupos[] = {tr(L"Entire screens"), tr(L"Windows")};
    for (int i = 0; i < 2; i++) {
        LVGROUP gr = {sizeof gr};
        gr.mask = LVGF_HEADER | LVGF_GROUPID;
        gr.pszHeader = (LPWSTR)grupos[i];
        gr.iGroupId = i + 1;
        ListView_InsertGroup(g.lista, -1, &gr);
    }
    g.atualizar = botao(h, tr(L"Refresh the list"), ID_ATUALIZAR);
    // i18n: a single line, best under 45 characters
    g.r_previa = rotulo(h, tr(L"How it looks on the goggles (1920 × 1080)"));
    g.encaixe = rotulo(h, L"", Tom::SUAVE);
    g.r_destino = rotulo(h, tr(L"Target"));
    g.destino = opcoes(h, ID_DESTINO);
    for (const wchar_t* t : TARGETS) ComboBox_AddString(g.destino, t);
    {
        Destino saved;  // stays on the default one if there is none, or if it is unknown
        saved.ler(utf8(ler_texto(L"Destino")));
        ComboBox_SetCurSel(g.destino, saved.tipo);
    }
    g.r_fps = rotulo(h, tr(L"Frames per second"));
    g.fps = opcoes(h, ID_FPS);
    g.r_mbps = rotulo(h, tr(L"Bitrate (Mb/s)"));
    g.mbps = opcoes(h, ID_MBPS);
    for (int v : MBPS) ComboBox_AddString(g.mbps, std::to_wstring(v).c_str());
    // i18n: a checkbox, best under 45 characters
    g.conteudo = caixa(h, tr(L"Only the window contents, without the frame"), ID_CONTEUDO, ler_dword(L"SoConteudo", 1) != 0);
    // i18n: a checkbox, best under 45 characters
    g.cursor = caixa(h, tr(L"Show the mouse pointer on the goggles"), ID_CURSOR, ler_dword(L"Cursor", 1) != 0);
    // i18n: a checkbox, best under 45 characters
    g.medidas_oculos = caixa(h, tr(L"Show the fps and the bitrate on the goggles"), ID_MEDIDAS_OCULOS, ler_dword(L"MedidasNosOculos", 0) != 0);
    g.r_tamanho = rotulo(h, tr(L"Size"));
    g.tamanho_medidas = opcoes(h, ID_TAMANHO_MEDIDAS);
    for (int v : TAMANHOS) ComboBox_AddString(g.tamanho_medidas, (std::to_wstring(v) + L" px").c_str());
    {
        const int salvo = mais_perto(TAMANHOS, std::size(TAMANHOS), (int)ler_dword(L"TamanhoMedidas", TAMANHO_MEDIDAS_PADRAO));
        ComboBox_SetCurSel(g.tamanho_medidas, indice_de(TAMANHOS, std::size(TAMANHOS), salvo, 0));
    }
    g.r_cor = rotulo(h, tr(L"Color"));
    g.cor_medidas = opcoes(h, ID_COR_MEDIDAS);
    {
        const uint32_t salva = ler_dword(L"CorMedidas", COR_MEDIDAS_PADRAO);
        int escolhida = 0;
        for (int i = 0; i < (int)std::size(CORES); i++) {
            ComboBox_AddString(g.cor_medidas, tr(CORES[i].nome));
            if (CORES[i].rgb == salva) escolhida = i;
        }
        ComboBox_SetCurSel(g.cor_medidas, escolhida);
    }
    habilitar_estilo_medidas();
    // i18n: a checkbox, best under 45 characters
    g.barra = caixa(h, tr(L"Hide the taskbar while sending an entire screen"), ID_BARRA, ler_dword(L"OcultarBarra", 1) != 0);
    // i18n: a checkbox, best under 45 characters
    g.energia = caixa(h, tr(L"Graphics card at maximum performance"), ID_ENERGIA, false);
    g.faixa.criar(h);
    g.transmitir = botao(h, tr(L"Transmit"), ID_TRANSMITIR, true);
    ler_energia();
}

LRESULT CALLBACK procedimento(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (comum(h, msg, wp, lp, r)) return r;
    switch (msg) {
        case WM_CREATE:
            g.pagina = h;
            barra_restaurar();  // from a transmission that ended without giving the taskbar back
            criar_controles();
            atualizar_lista();
            atualizar_controles();
            g.faixa.mostrar(Tom::NORMAL, tr(L"Stopped"));
            show_target();
            g.experimental = !card_is_nvidia();
            show_experimental_notice();
            SetTimer(h, TIMER_PREVIA, 500, nullptr);
            return 0;
        case WM_SIZE: dispor(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_TIMER:
            if (wp == TIMER_PREVIA && area_visivel(Area::VTX)) conferir_selecionado();
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_ATUALIZAR: atualizar_lista(); break;
                case ID_TRANSMITIR:
                    if (g.situacao == Situacao::PARADO)
                        iniciar();
                    else
                        parar();
                    break;
                case ID_CONTEUDO: ao_conteudo(); break;
                case ID_CURSOR:
                case ID_MEDIDAS_OCULOS: ao_mostrar_nos_oculos(); break;
                case ID_BARRA: ajustar_barra(); break;
                case ID_ENERGIA: ao_energia(); break;
                case ID_DESTINO:
                    if (HIWORD(wp) == CBN_SELCHANGE) {
                        g.prova = {};
                        show_target();
                        salvar_ajustes();
                    }
                    break;
                case ID_FPS:
                case ID_MBPS:
                    if (HIWORD(wp) == CBN_SELCHANGE) ao_trocar_taxa(LOWORD(wp));
                    break;
                case ID_TAMANHO_MEDIDAS:
                case ID_COR_MEDIDAS:
                    if (HIWORD(wp) == CBN_SELCHANGE) ao_mostrar_nos_oculos();
                    break;
            }
            return 0;
        case WM_NOTIFY: {
            const NMHDR* n = (const NMHDR*)lp;
            if (n->idFrom != ID_LISTA) return 0;
            if (n->code == LVN_ITEMCHANGED) {
                const NMLISTVIEW* v = (const NMLISTVIEW*)lp;
                if ((v->uChanged & LVIF_STATE) && ((v->uNewState ^ v->uOldState) & LVIS_SELECTED)) ao_selecionar();
            } else if (n->code == NM_DBLCLK && g.situacao == Situacao::PARADO) {
                iniciar();
            } else if (n->code == NM_SETFOCUS || n->code == NM_KILLFOCUS) {
                InvalidateRect(h, nullptr, FALSE);
            } else if (n->code == NM_CUSTOMDRAW) {
                return pintar_lista(*(NMLVCUSTOMDRAW*)lp);
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            g.faixa.pintar(dc, h);
            contornar(dc, h, g.lista);
            pintar_previa(dc);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_APP_AVISO: {
            std::unique_ptr<std::string> s((std::string*)lp);
            const std::wstring t = capitalizar(larga(*s));
            switch ((Evento)wp) {
                case Evento::PROCURANDO:
                    mostrar_andamento(Tom::ESPERA, tr(L"Looking for the goggles…"));
                    escrever(g.faixa.detalhe, t);
                    break;
                case Evento::CONECTADO:
                    mostrar_andamento(Tom::BOM, tr(L"Transmitting to the goggles"));
                    escrever(g.faixa.detalhe, t);
                    break;
                case Evento::CAIU:
                case Evento::AVISO: mostrar_andamento(Tom::ESPERA, t); break;
                case Evento::ERRO: mostrar_andamento(Tom::RUIM, t); break;
                case Evento::IMAGEM:
                    if (g.situacao == Situacao::TRANSMITINDO) escrever(g.encaixe, texto_indo(*s));
                    break;
                default: escrever(g.faixa.detalhe, t); break;
            }
            return 0;
        }
        case WM_APP_MEDIDAS: {
            std::unique_ptr<Medidas> m((Medidas*)lp);
            if (g.situacao != Situacao::TRANSMITINDO) return 0;
            auto n = [](double v, int casas) { return utf8(numero(v, casas)); };
            // i18n: a single line of stats, keep it short; "source" is how often what is on the PC changes
            std::string s = formatar(tr("%s fps · %s Mb/s · source %s fps · max interval %s ms · encoding %s ms"), n(m->fps, 0).c_str(),
                                     n(m->mbps, 1).c_str(), n(m->imagens, 0).c_str(), n(m->tique_max_ms, 1).c_str(), n(m->cod_med_ms, 1).c_str());
            const uint64_t atrasos = m->longos + m->pulados;
            if (atrasos) s += " · " + formatar(tr_n("%llu delay", "%llu delays", atrasos), (unsigned long long)atrasos);
            escrever(g.faixa.medidas, larga(s));
            const bool anotar = agora() - g.registrado >= 10;
            if (anotar) {
                g.registrado = agora();
                registrar("vtx", s);
            }
            if (!m->oculos.empty()) {
                std::wstring o = larga(m->oculos);
                for (size_t i = 1; i + 1 < o.size(); i++)
                    if (o[i] == L'.' && iswdigit(o[i - 1]) && iswdigit(o[i + 1])) o[i] = (wchar_t)idioma::atual().decimal;  // as in the other stats
                const std::string nos_oculos = formatar(tr("on the goggles: %s"), utf8(o).c_str());
                escrever(g.faixa.detalhe, capitalizar(larga(nos_oculos)));
                if (anotar) registrar("vtx", nos_oculos);
            }
            if (g.faixa.tom == Tom::ESPERA && m->fps > 0) mostrar_andamento(Tom::BOM, tr(L"Transmitting to the goggles"));
            return 0;
        }
        case WM_APP_PAROU:
            if (g.motor.joinable()) g.motor.join();
            if (g.envio) g.experimental = g.envio->experimental || !card_is_nvidia();
            g.envio.reset();
            if (g.situacao == Situacao::TRANSMITINDO) avisar_na_bandeja(tr(L"The transmission stopped"), texto_de(g.faixa.estado));
            g.situacao = Situacao::PARADO;
            ajustar_barra();
            atualizar_controles();
            atividade(Area::VTX, L"", Tom::SUAVE);
            if (g.faixa.tom != Tom::RUIM) g.faixa.mostrar(Tom::NORMAL, tr(L"Stopped"));
            mostrar_instrucao();
            show_experimental_notice();
            atualizar_previa();
            return 0;
        case WM_DESTROY:
            KillTimer(h, TIMER_PREVIA);
            if (g.miniatura) DwmUnregisterThumbnail(g.miniatura);
            g.miniatura = nullptr;
            return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// --- What the window calls ------------------------------------------------------------------

HWND criar(HWND pai, const std::wstring& fonte_pedida) {
    g.fonte_pedida = fonte_pedida;
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = procedimento;
    wc.hInstance = instancia();
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = CLASSE;
    RegisterClassExW(&wc);
    return CreateWindowExW(WS_EX_CONTROLPARENT, CLASSE, L"VTX", WS_CHILD | WS_CLIPCHILDREN | WS_GROUP, 0, 0, 10, 10, pai, nullptr,
                           instancia(), nullptr);
}

bool transmitindo() { return g.situacao != Situacao::PARADO; }

bool usando_rede() { return transmitindo() && g.envio->o.destino.over_network(); }

void atender(const Pedido& p) {
    if (!p.destino.empty() && g.situacao == Situacao::PARADO) {
        if (!g.prova.ler(p.destino)) {
            g.faixa.mostrar(Tom::RUIM, larga(formatar(tr("The target is tinkerglass, tinkerglass-n3 or visor, not %s"), p.destino.c_str())));
            return;  // without transmitting to another one in its place
        }
        ComboBox_SetCurSel(g.destino, g.prova.tipo);
        show_target();
    }
    if (!p.encoder.empty() && g.situacao == Situacao::PARADO && !read_encoder(p.encoder, g.encoder)) {
        g.faixa.mostrar(Tom::RUIM, larga(formatar(tr("The encoder is nvidia or windows, not %s"), p.encoder.c_str())));
        return;
    }
    if (!p.fonte.empty()) {
        atualizar_lista();
        if (!escolher_por_texto(p.fonte, false)) {
            g.faixa.mostrar(Tom::RUIM, larga(formatar(tr("Could not find the source %s"), utf8(p.fonte).c_str())));
            return;  // without transmitting something else in its place
        }
    }
    if (p.transmitir) iniciar();
    if (p.parar) parar();
}

void ao_ativar() {
    if (area_visivel(Area::VTX))
        atualizar_lista();
    else
        atualizar_previa();  // removes the thumbnail, which Windows puts on top of everything
}

void ao_mudar_tema() { atualizar_lista(); }

void encerrar() { parar_e_esperar(); }

}  // namespace pagina_vtx
