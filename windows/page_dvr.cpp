// page_dvr.cpp: the page that converts the recordings of Visor's analog DVR, the VISR_…_UNPROCESSED.mp4
// files, into full-height video without interlacing. The recordings come in with the button or by dragging, and
// are converted one at a time, to the chosen folder, which is remembered; the original does not change. The
// engine is dvr.h, the same one as in the command line.

#include "dvr.h"
#include "window.h"

#include <shobjidl.h>

#include <memory>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace pagina_dvr {

using namespace janela;

const wchar_t* CLASSE = L"goggles-utils.dvr";

enum : int { ID_LISTA = 400, ID_ADICIONAR, ID_TIRAR, ID_QUALIDADE, ID_TAXA, ID_MAXIMO, ID_VIDEOS, ID_CONVERTER, ID_PASTA, ID_IMAGEM, ID_CONSUMO };
constexpr UINT WM_APP_ANDAMENTO = WM_APP + 1, WM_APP_TERMINOU = WM_APP + 2;
constexpr int LARGURA_DO_CONVERTER = 160;  // or more, if the language needs it; in 96 DPI pixels, like those in dispor

struct Opcao {
    const wchar_t* nome;
    int valor;
};
constexpr Opcao TAXAS[] = {
    // i18n: a choice of the DVR bitrate: the one that the Quality choice asks for
    {N_(L"Set by quality"), 0},
    {N_(L"1 Mb/s (~8 MB/min)"), 1},   {N_(L"2 Mb/s (~15 MB/min)"), 2},  {N_(L"4 Mb/s (~30 MB/min)"), 4},    {N_(L"6 Mb/s (~45 MB/min)"), 6},
    {N_(L"8 Mb/s (~60 MB/min)"), 8},  {N_(L"12 Mb/s (~90 MB/min)"), 12}, {N_(L"20 Mb/s (~150 MB/min)"), 20}};
constexpr Opcao MAXIMOS[] = {{N_(L"No limit"), 0},  {N_(L"10 MB (Discord)"), 10}, {N_(L"25 MB (email)"), 25}, {N_(L"50 MB"), 50},
                             {N_(L"100 MB"), 100},  {N_(L"250 MB"), 250},         {N_(L"500 MB"), 500}};
constexpr Opcao CONSUMOS[] = {
    {N_(L"No limit"), 0},
    // i18n: a choice of the power limit: the graphics card draws up to that many watts
    {N_(L"Card up to 300 W"), 300}, {N_(L"Card up to 250 W"), 250}, {N_(L"Card up to 200 W"), 200}, {N_(L"Card up to 150 W"), 150}};

enum class Estado { ESPERANDO, CONVERTENDO, PRONTA, FALHOU };

struct Item {
    std::wstring entrada, saida, situacao;
    Estado estado = Estado::ESPERANDO;
};

struct Andamento {
    dvr::Fase fase;
    double feito;
};

struct {
    HWND pagina = nullptr, lista = nullptr, adicionar = nullptr, tirar = nullptr, qualidade = nullptr, taxa = nullptr, maximo = nullptr,
         videos = nullptr, converter = nullptr, r_lista = nullptr, r_imagem = nullptr, imagem = nullptr, r_qualidade = nullptr, r_taxa = nullptr,
         r_maximo = nullptr, r_consumo = nullptr, consumo = nullptr, r_pasta = nullptr, escolher_pasta = nullptr, pasta = nullptr, explicacao = nullptr;
    Faixa faixa;
    std::vector<std::unique_ptr<Item>> itens;
    Item* atual = nullptr;  // the one being converted
    std::unique_ptr<dvr::Conversao> conversao;
    std::thread motor;
    bool parando = false;
    dvr::Fase fase = dvr::Fase::LENDO;
    double fase_desde = 0;
} g;

bool convertendo() { return g.atual != nullptr; }

// The chosen folder, and by default the same one as for the LiveView recordings.
std::wstring pasta_de_saida() {
    const std::wstring escolhida = ler_texto(L"DvrPasta");
    return escolhida.empty() ? pasta_dos_videos() : escolhida;
}

std::wstring nome_da_pasta() {  // without creating the default one just to show it
    const std::wstring escolhida = ler_texto(L"DvrPasta");
    // i18n: the Videos folder of Windows, with the name File Explorer gives it in this language
    return escolhida.empty() ? tr(L"Videos") + std::wstring(L"\\Goggles Utils") : escolhida;
}

std::wstring so_o_nome(const std::wstring& caminho) { return caminho.substr(caminho.find_last_of(L'\\') + 1); }

// --- The list -------------------------------------------------------------------------------

int linha_de(const Item* it) {
    for (size_t i = 0; i < g.itens.size(); i++)
        if (g.itens[i].get() == it) return (int)i;
    return -1;
}

Item* selecionado() {
    const int i = ListView_GetNextItem(g.lista, -1, LVNI_SELECTED);
    return i >= 0 && i < (int)g.itens.size() ? g.itens[i].get() : nullptr;
}

Item* proxima() {
    for (const auto& it : g.itens)
        if (it->estado == Estado::ESPERANDO) return it.get();
    return nullptr;
}

void dispor(int largura, int altura);

void mostrar_botoes() {
    const Item* s = selecionado();
    const int antes = largura_do_botao(g.converter, LARGURA_DO_CONVERTER);
    escrever(g.converter, !convertendo() ? tr(L"Convert") : g.parando ? tr(L"Stopping…") : tr(L"Stop"));
    if (largura_do_botao(g.converter, LARGURA_DO_CONVERTER) != antes) {
        RECT r;
        GetClientRect(g.pagina, &r);
        dispor(r.right, r.bottom);
    }
    habilitar(g.converter, convertendo() ? !g.parando : proxima() != nullptr);
    habilitar(g.tirar, s && s != g.atual);
    // The chosen bitrate applies instead of the quality.
    const bool pela_qualidade = ComboBox_GetCurSel(g.taxa) <= 0;
    habilitar(g.qualidade, pela_qualidade);
    habilitar(g.r_qualidade, pela_qualidade);
}

void por_situacao(Item& it, Estado e, const std::wstring& texto) {
    it.estado = e;
    if (it.situacao == texto) return;
    it.situacao = texto;
    const int i = linha_de(&it);
    ListView_SetItemText(g.lista, i, 1, it.situacao.data());
    if (selecionado() == &it && !convertendo()) escrever(g.faixa.detalhe, texto);
}

// A recording that is already in the list goes back to the queue, to be converted with other options.
void adicionar(const std::wstring& caminho) {
    for (const auto& it : g.itens) {
        if (minusculas(it->entrada) != minusculas(caminho)) continue;
        if (it.get() != g.atual) por_situacao(*it, Estado::ESPERANDO, tr(L"Queued"));
        return;
    }
    g.itens.push_back(std::make_unique<Item>());
    Item& it = *g.itens.back();
    it.entrada = caminho;
    std::wstring nome = so_o_nome(caminho);
    LVITEMW li = {};
    li.mask = LVIF_TEXT;
    li.iItem = (int)g.itens.size() - 1;
    li.pszText = nome.data();
    ListView_InsertItem(g.lista, &li);
    por_situacao(it, Estado::ESPERANDO, tr(L"Queued"));
}

void ao_adicionar() {
    mostrar_botoes();
    InvalidateRect(g.lista, nullptr, TRUE);
    if (convertendo() || !proxima()) return;
    g.faixa.mostrar(Tom::NORMAL, tr(L"Click Convert"));
    // i18n: one line, cut at the end if it does not fit: up to some 75 characters, with the folder
    escrever(g.faixa.medidas, larga(formatar(tr("The videos go to %s, and the recordings stay as they are."), utf8(nome_da_pasta()).c_str())));
}

void escolher_arquivos() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    const COMDLG_FILTERSPEC tipos[] = {{tr(L"MP4 recordings"), L"*.mp4"}, {tr(L"All files"), L"*.*"}};
    d->SetTitle(tr(L"Analog DVR recordings"));
    d->SetFileTypes((UINT)std::size(tipos), tipos);
    d->SetOptions(FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM);
    IShellItemArray* escolhidos = nullptr;
    if (SUCCEEDED(d->Show(principal())) && SUCCEEDED(d->GetResults(&escolhidos))) {
        DWORD n = 0;
        escolhidos->GetCount(&n);
        for (DWORD i = 0; i < n; i++) {
            IShellItem* item = nullptr;
            PWSTR caminho = nullptr;
            if (FAILED(escolhidos->GetItemAt(i, &item))) continue;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &caminho))) adicionar(caminho);
            CoTaskMemFree(caminho);
            item->Release();
        }
        escolhidos->Release();
        ao_adicionar();
    }
    d->Release();
}

void mudar_pasta() {
    IFileOpenDialog* d = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return;
    d->SetTitle(tr(L"Folder for the converted videos"));
    d->SetOptions(FOS_PICKFOLDERS | FOS_PATHMUSTEXIST | FOS_FORCEFILESYSTEM);
    IShellItem *atual = nullptr, *escolhida = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(pasta_de_saida().c_str(), nullptr, IID_PPV_ARGS(&atual)))) {
        d->SetFolder(atual);
        atual->Release();
    }
    if (SUCCEEDED(d->Show(principal())) && SUCCEEDED(d->GetResult(&escolhida))) {
        PWSTR caminho = nullptr;
        if (SUCCEEDED(escolhida->GetDisplayName(SIGDN_FILESYSPATH, &caminho))) gravar_texto(L"DvrPasta", caminho);
        CoTaskMemFree(caminho);
        escolhida->Release();
        escrever(g.pasta, nome_da_pasta());
    }
    d->Release();
}

void receber_arrastados(HDROP soltos) {
    const UINT n = DragQueryFileW(soltos, 0xffffffff, nullptr, 0);
    for (UINT i = 0; i < n; i++) {
        std::wstring c((size_t)DragQueryFileW(soltos, i, nullptr, 0) + 1, L'\0');
        c.resize(DragQueryFileW(soltos, i, c.data(), (UINT)c.size()));
        const DWORD a = GetFileAttributesW(c.c_str());
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) adicionar(c);
    }
    DragFinish(soltos);
    ao_adicionar();
}

std::wstring fila() {
    std::wstring r;
    for (const auto& it : g.itens)
        if (it->estado == Estado::ESPERANDO) r += it->entrada + L"\n";
    return r;
}

void receber_fila(const std::wstring& caminhos) {
    for (size_t de = 0, ate; (ate = caminhos.find(L'\n', de)) != std::wstring::npos; de = ate + 1) adicionar(caminhos.substr(de, ate - de));
    ao_adicionar();
}

void tirar_da_lista() {
    const Item* s = selecionado();
    if (!s || s == g.atual) return;
    const int i = linha_de(s);
    g.itens.erase(g.itens.begin() + i);  // before the row: removing it reports that the selection changed
    ListView_DeleteItem(g.lista, i);
    const int fica = std::min(i, (int)g.itens.size() - 1);
    if (fica >= 0) ListView_SetItemState(g.lista, fica, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    mostrar_botoes();
}

void abrir_video() {
    const Item* s = selecionado();
    if (s && s->estado == Estado::PRONTA) ShellExecuteW(principal(), L"open", s->saida.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

// The selected row and the color of each status are painted here, as in the VTX list.
LRESULT pintar_lista(NMLVCUSTOMDRAW& d) {
    const HDC dc = d.nmcd.hdc;
    if (d.nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW | (g.itens.empty() ? CDRF_NOTIFYPOSTPAINT : 0);
    if (d.nmcd.dwDrawStage == CDDS_POSTPAINT) {
        RECT r;
        GetClientRect(g.lista, &r);
        // On Windows 11, the theme draws the column lines in the empty list too, and the line would cut the text.
        if (!alto_contraste()) FillRect(dc, &r, pincel(cores().campo));
        InflateRect(&r, -S(24), -S(24));
        const HGDIOBJ antes = SelectObject(dc, fonte());
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, cores().suave);
        DrawTextW(dc, tr(L"Drag the Visor analog DVR recordings here, the VISR_…_UNPROCESSED.mp4 files, or click Add."), -1, &r,
                  DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, antes);
        return CDRF_DODEFAULT;
    }
    const size_t i = d.nmcd.dwItemSpec;
    if (alto_contraste() || i >= g.itens.size()) return CDRF_DODEFAULT;
    const bool escolhida = (ListView_GetItemState(g.lista, (int)i, LVIS_SELECTED) & LVIS_SELECTED) != 0;
    if (d.nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        if (escolhida) {
            RECT linha;
            ListView_GetItemRect(g.lista, (int)i, &linha, LVIR_BOUNDS);
            FillRect(dc, &linha, pincel(cores().escolhida));
            linha.right = linha.left + S(3);
            FillRect(dc, &linha, pincel(cores().destaque));
            d.nmcd.uItemState &= ~(UINT)(CDIS_SELECTED | CDIS_FOCUS);
        }
        return CDRF_NOTIFYSUBITEMDRAW;
    }
    if (d.nmcd.dwDrawStage != (CDDS_ITEMPREPAINT | CDDS_SUBITEM)) return CDRF_DODEFAULT;
    const Estado e = g.itens[i]->estado;
    d.clrText = d.iSubItem == 0 ? cores().texto : cor(e == Estado::PRONTA ? Tom::BOM : e == Estado::FALHOU ? Tom::RUIM : e == Estado::CONVERTENDO ? Tom::ESPERA : Tom::SUAVE);
    d.clrTextBk = escolhida ? cores().escolhida : cores().campo;
    return CDRF_NEWFONT;
}

// --- The options ----------------------------------------------------------------------------

std::wstring explicar(dvr::Imagem i) {
    const wchar_t* t = i == dvr::Imagem::MELHORADA ? tr(L"Each frame is completed with the neighboring fields, following the motion, and comes out with less noise and more sharpness.")
                       : i == dvr::Imagem::COM_IA  ? tr(L"The Enhanced image at twice the size, through a neural network: cleaner outlines and lettering, and the finest "
                                                        L"texture a little smoother. Takes about four times as long, and needs a good graphics card.")
                                                   : tr(L"Like the Visor converter: joins the fields and removes the interlacing, and leaves the rest as it is.");
    return std::wstring(t) + L"\n\n" + tr(L"The video has 59.94 fps in NTSC and 50 in PAL, and keeps the date of the recording.");
}

template <size_t N>
void preencher(HWND h, const Opcao (&opcoes)[N], const wchar_t* ajuste, int de_fabrica = 0) {
    const int salvo = (int)ler_dword(ajuste, (DWORD)de_fabrica);
    for (size_t i = 0; i < N; i++) {
        ComboBox_AddString(h, tr(opcoes[i].nome));
        if (!i || opcoes[i].valor == salvo) ComboBox_SetCurSel(h, (int)i);
    }
}

dvr::Ajustes ajustes() {
    dvr::Ajustes o;
    o.imagem = (dvr::Imagem)std::max(0, ComboBox_GetCurSel(g.imagem));
    o.qualidade = std::max(0, ComboBox_GetCurSel(g.qualidade));
    o.kbps = TAXAS[std::max(0, ComboBox_GetCurSel(g.taxa))].valor * 1000;
    o.maximo = MAXIMOS[std::max(0, ComboBox_GetCurSel(g.maximo))].valor * 1000000ull;
    o.watts = CONSUMOS[std::max(0, ComboBox_GetCurSel(g.consumo))].valor;
    return o;
}

void ao_mudar_opcao() {
    const dvr::Ajustes o = ajustes();
    escrever(g.explicacao, explicar(o.imagem));
    gravar_dword(L"DvrImagem", (DWORD)o.imagem);
    gravar_dword(L"DvrQualidade", (DWORD)o.qualidade);
    gravar_dword(L"DvrMbps", (DWORD)(o.kbps / 1000));
    gravar_dword(L"DvrMaximo", (DWORD)(o.maximo / 1000000));
    gravar_dword(L"DvrWatts", (DWORD)o.watts);
    mostrar_botoes();
}

// --- The conversion -------------------------------------------------------------------------

// Without overwriting what already exists: VISR_0001.mp4, VISR_0001 (2).mp4…
std::wstring caminho_livre(const std::wstring& nome) {
    std::wstring base = pasta_de_saida();
    if (base.back() != L'\\') base += L'\\';  // the root of a drive already has its own
    base += nome.substr(0, nome.size() - 4);
    std::wstring c = base + L".mp4";
    for (int i = 2; GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES; i++) c = base + L" (" + std::to_wstring(i) + L").mp4";
    return c;
}

void registrar_linhas(const std::string& t) {
    for (size_t de = 0; de < t.size();) {
        const size_t ate = std::min(t.find('\n', de), t.size());
        registrar("dvr", t.substr(de, ate - de));
        de = ate + 1;
    }
}

void converter_proxima() {
    Item* it = proxima();
    if (!it || convertendo()) return;
    g.atual = it;
    g.parando = false;
    it->saida = caminho_livre(dvr::nome_da_saida(it->entrada));
    g.conversao = std::make_unique<dvr::Conversao>();
    dvr::Conversao* c = g.conversao.get();
    c->o = ajustes();
    c->avisar = registrar_linhas;
    const HWND h = g.pagina;
    c->andar = [h, ultimo = 0.0](dvr::Fase f, double feito) mutable {
        if (agora() - ultimo < 0.2) return;
        ultimo = agora();
        PostMessageW(h, WM_APP_ANDAMENTO, 0, (LPARAM) new Andamento{f, feito});
    };
    registrar("dvr", formatar(tr("converting %s"), utf8(it->entrada).c_str()));
    g.fase = dvr::Fase::LENDO;
    g.fase_desde = agora();
    por_situacao(*it, Estado::CONVERTENDO, tr(L"Reading…"));
    g.faixa.mostrar(Tom::BOM, capitalizar(larga(formatar(tr("converting %s"), utf8(so_o_nome(it->entrada)).c_str()))));
    escrever(g.faixa.medidas, tr(L"Reading the recording…"));
    escrever(g.faixa.detalhe, L"");
    atividade(Area::DVR, tr(L"converting"), Tom::BOM);  // i18n: shown after the name of the area: "DVR · converting"
    mostrar_botoes();
    g.motor = std::thread([c, h, entrada = it->entrada, saida = it->saida] {
        SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);  // the PC does not go to sleep midway
        c->o.codificador = dvr::codificador_deste_pc();
        PostMessageW(h, WM_APP_TERMINOU, 0, (LPARAM) new dvr::Convertido(c->converter(entrada, saida)));
    });
}

void parar() {
    if (!convertendo()) return;
    g.parando = true;
    g.conversao->parar = true;
    mostrar_botoes();
}

void ao_andar(const Andamento& a) {
    if (!convertendo() || g.parando) return;
    if (a.fase != g.fase) {
        g.fase = a.fase;
        g.fase_desde = agora();
    }
    const int feito = (int)std::floor(a.feito * 100);
    const std::string fase = a.fase == dvr::Fase::LENDO         ? tr("Reading the recording")
                             : a.fase == dvr::Fase::CONVERTENDO ? utf8(capitalizar(tr(L"converting")))
                                                                : tr("Adjusting to the maximum size");
    // i18n: what is being done, and how much of it is done: "Converting, 45%"
    por_situacao(*g.atual, Estado::CONVERTENDO, larga(formatar(tr("%s, %d%%"), fase.c_str(), feito)));
    std::string t = formatar(tr("%s · %d%%"), fase.c_str(), feito);
    const double andou = agora() - g.fase_desde;
    if (a.fase != dvr::Fase::LENDO && andou > 1.5 && a.feito > 0.02) {
        const int faltam = (int)std::ceil(andou * (1 - a.feito) / a.feito);
        // i18n: "Converting · 45% · 1:23 left", in minutes and seconds
        t = formatar(tr("%s · %d%% · %d:%02d left"), fase.c_str(), feito, faltam / 60, faltam % 60);
    }
    escrever(g.faixa.medidas, larga(t));
}

std::wstring contar_resultado(const Item& it, const dvr::Convertido& r) {
    const std::string nome = utf8(so_o_nome(it.saida)), mb = utf8(numero(r.bytes / 1e6, 1)), taxa = utf8(numero(r.kbps / 1000.0, 1));
    // i18n: the converted file, its size and, in the second one, the bitrate that made it fit in the maximum size
    std::string t = !r.kbps ? formatar(tr("%s, %s MB"), nome.c_str(), mb.c_str()) : formatar(tr("%s, %s MB, at %s Mb/s to fit"), nome.c_str(), mb.c_str(), taxa.c_str());
    if (!r.aviso.empty()) t += "; " + r.aviso;
    if (r.sem_marcas) t += std::string("; ") + tr("without the marks, the order of the fields is a guess");
    return larga(t);
}

void ao_terminar(const dvr::Convertido& r) {
    g.motor.join();
    g.conversao.reset();
    Item& it = *g.atual;
    g.atual = nullptr;
    const bool parou = r.parou;
    if (parou) {
        por_situacao(it, Estado::ESPERANDO, tr(L"Stopped: queued"));
    } else if (!r.erro.empty()) {
        por_situacao(it, Estado::FALHOU, larga(formatar(tr("Not converted: %s"), r.erro.c_str())));
    } else {
        por_situacao(it, Estado::PRONTA, contar_resultado(it, r));
    }
    registrar("dvr", utf8(it.situacao));
    if (!parou && proxima()) {
        converter_proxima();
        return;
    }
    int prontas = 0, falhas = 0;
    for (const auto& i : g.itens) {
        prontas += i->estado == Estado::PRONTA;
        falhas += i->estado == Estado::FALHOU;
    }
    const std::wstring resumo =
        parou    ? tr(L"Stopped")
        : falhas ? larga(formatar(tr_n("%d recording converted, %d failed", "%d recordings converted, %d failed", prontas), prontas, falhas))
                 : larga(formatar(tr_n("%d recording converted", "%d recordings converted", prontas), prontas));
    g.faixa.mostrar(parou ? Tom::NORMAL : falhas ? Tom::RUIM : Tom::BOM, resumo);
    // i18n: one line, cut at the end if it does not fit: up to some 75 characters, with the folder
    escrever(g.faixa.medidas, prontas ? larga(formatar(tr("The videos are in %s. Double-click a line to open its video."), utf8(nome_da_pasta()).c_str())) : L"");
    escrever(g.faixa.detalhe, it.situacao);
    atividade(Area::DVR, L"", Tom::SUAVE);
    if (!parou) avisar_na_bandeja(tr(L"The conversion is finished"), resumo);
    mostrar_botoes();
}

void encerrar() {
    if (g.conversao) g.conversao->parar = true;
    if (g.motor.joinable()) g.motor.join();
}

// --- The window -----------------------------------------------------------------------------

// The widest option of a drop-down list, with the arrow and the margins.
int largura_das_opcoes(HWND h) {
    HDC dc = GetDC(h);
    const HGDIOBJ antes = SelectObject(dc, fonte());
    int l = 0;
    for (int i = 0; i < ComboBox_GetCount(h); i++) {
        std::wstring t((size_t)ComboBox_GetLBTextLen(h, i) + 1, L'\0');
        t.resize((size_t)std::max(0, ComboBox_GetLBText(h, i, t.data())));
        SIZE s = {};
        GetTextExtentPoint32W(dc, t.c_str(), (int)t.size(), &s);
        l = std::max(l, (int)s.cx);
    }
    SelectObject(dc, antes);
    ReleaseDC(h, dc);
    return sem_escala(l) + 34;
}

// The height of the longest explanation, so that the column does not change width with the chosen image.
int altura_das_explicacoes(int largura) {
    HDC dc = GetDC(g.explicacao);
    const HGDIOBJ antes = SelectObject(dc, fonte());
    LONG a = 0;
    for (int i = 0; i < (int)std::size(dvr::IMAGENS); i++) {
        RECT r = {0, 0, S(largura), 0};
        DrawTextW(dc, explicar((dvr::Imagem)i).c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
        a = std::max(a, r.bottom);
    }
    SelectObject(dc, antes);
    ReleaseDC(g.explicacao, dc);
    return sem_escala(a) + 1;
}

void dispor(int largura, int altura) {
    constexpr int COLUNA_MAXIMA = 420;
    const int l = sem_escala(largura), topo = sem_escala(altura) - Faixa::ALTURA;
    const HWND pares[][2] = {{g.r_imagem, g.imagem}, {g.r_qualidade, g.qualidade}, {g.r_taxa, g.taxa}, {g.r_maximo, g.maximo}, {g.r_consumo, g.consumo}};
    // The options column grows with the names and the options of another language, and until the explanation fits below.
    int nomes = std::max(110, largura_do_rotulo(g.r_pasta)), caixas = largura_do_botao(g.escolher_pasta, 180);
    for (const auto& [nome, caixa] : pares) {
        nomes = std::max(nomes, largura_do_rotulo(nome));
        caixas = std::max(caixas, largura_das_opcoes(caixa));
    }
    int coluna = std::max(300, nomes + 4 + caixas);
    const int cabe = topo - (37 + 38 * (int)std::size(pares) + 64) - 16;
    while (coluna < COLUNA_MAXIMA && altura_das_explicacoes(coluna) > cabe) coluna += 10;
    caixas = coluna - nomes - 4;
    const int x = l - 16 - coluna, x_caixas = x + nomes + 4;
    const int adicionar = largura_do_botao(g.adicionar, 170);
    por(g.r_lista, 16, 12, 300, 20);
    por(g.lista, 17, 37, x - 34, topo - 37 - 54);
    por(g.adicionar, 16, topo - 42, adicionar, 30);
    por(g.tirar, 16 + adicionar + 10, topo - 42, largura_do_botao(g.tirar, 130), 30);
    int y = 37;
    for (const auto& [nome, caixa] : pares) {
        por(nome, x, y + 4, nomes, 20);
        por(caixa, x_caixas, y, caixas, 300);
        y += 38;
    }
    por(g.r_pasta, x, y + 6, nomes, 20);
    por(g.escolher_pasta, x_caixas, y, caixas, 30);
    por(g.pasta, x, y + 36, coluna, 20);
    y += 64;
    por(g.explicacao, x, y + 8, coluna, std::max(0, topo - y - 16));
    const int converter = largura_do_botao(g.converter, LARGURA_DO_CONVERTER), videos = largura_do_botao(g.videos, 130), livre = l - 16 - converter - 12 - videos;
    por(g.converter, l - 16 - converter, topo + 24, converter, 48);
    por(g.videos, livre, topo + 32, videos, 32);
    g.faixa.dispor(topo, livre);
    const int nome = S(230);
    ListView_SetColumnWidth(g.lista, 0, nome);
    ListView_SetColumnWidth(g.lista, 1, S(x - 34) - nome - GetSystemMetricsForDpi(SM_CXVSCROLL, dpi()));
    InvalidateRect(g.pagina, nullptr, TRUE);
}

void criar_controles() {
    // The creation order is the Tab order.
    const HWND h = g.pagina;
    g.r_lista = rotulo(h, tr(L"Recordings"));
    g.lista = controle(h, WC_LISTVIEWW, tr(L"Recordings"), LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_NOCOLUMNHEADER | WS_TABSTOP, ID_LISTA);
    ListView_SetExtendedListViewStyle(g.lista, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    for (int i = 0; i < 2; i++) {
        LVCOLUMNW c = {};
        c.mask = LVCF_WIDTH;
        c.cx = 100;
        ListView_InsertColumn(g.lista, i, &c);
    }
    g.adicionar = botao(h, tr(L"Add recordings…"), ID_ADICIONAR);
    g.tirar = botao(h, tr(L"Remove from the list"), ID_TIRAR);
    g.r_imagem = rotulo(h, tr(L"Image"));
    g.imagem = opcoes(h, ID_IMAGEM);
    for (const wchar_t* i : dvr::IMAGENS) ComboBox_AddString(g.imagem, tr(i));
    ComboBox_SetCurSel(g.imagem, (int)std::min<DWORD>(ler_dword(L"DvrImagem", 0), (DWORD)std::size(dvr::IMAGENS) - 1));
    g.r_qualidade = rotulo(h, tr(L"Quality"));
    g.qualidade = opcoes(h, ID_QUALIDADE);
    for (const dvr::Qualidade& q : dvr::QUALIDADES) ComboBox_AddString(g.qualidade, tr(q.nome));
    ComboBox_SetCurSel(g.qualidade, (int)std::min<DWORD>(ler_dword(L"DvrQualidade", dvr::ALTA), (DWORD)std::size(dvr::QUALIDADES) - 1));
    g.r_taxa = rotulo(h, tr(L"Bitrate"));
    g.taxa = opcoes(h, ID_TAXA);
    preencher(g.taxa, TAXAS, L"DvrMbps");
    g.r_maximo = rotulo(h, tr(L"Maximum size"));
    g.maximo = opcoes(h, ID_MAXIMO);
    preencher(g.maximo, MAXIMOS, L"DvrMaximo");
    g.r_consumo = rotulo(h, tr(L"Power limit"));
    g.consumo = opcoes(h, ID_CONSUMO);
    preencher(g.consumo, CONSUMOS, L"DvrWatts", dvr::WATTS_DE_FABRICA);
    g.r_pasta = rotulo(h, tr(L"Output folder"));
    g.escolher_pasta = botao(h, tr(L"Choose…"), ID_PASTA);
    g.pasta = rotulo(h, nome_da_pasta().c_str(), Tom::SUAVE);
    SetWindowLongPtrW(g.pasta, GWL_STYLE, GetWindowLongPtrW(g.pasta, GWL_STYLE) | SS_PATHELLIPSIS);
    g.explicacao = rotulo(h, explicar(ajustes().imagem).c_str(), Tom::SUAVE);
    g.faixa.criar(h);
    g.videos = botao(h, tr(L"Show the videos"), ID_VIDEOS);
    g.converter = botao(h, tr(L"Convert"), ID_CONVERTER, true);
}

void ao_avisar_da_lista(const NMHDR& n) {
    if (n.code == LVN_ITEMCHANGED) {
        mostrar_botoes();
        if (const Item* s = selecionado(); s && !convertendo()) escrever(g.faixa.detalhe, s->situacao);
    } else if (n.code == NM_DBLCLK || n.code == NM_RETURN) {
        abrir_video();
    } else if (n.code == LVN_KEYDOWN && ((const NMLVKEYDOWN&)n).wVKey == VK_DELETE) {
        tirar_da_lista();
    } else if (n.code == NM_SETFOCUS || n.code == NM_KILLFOCUS) {
        InvalidateRect(g.pagina, nullptr, FALSE);
    }
}

LRESULT CALLBACK procedimento(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT r = 0;
    if (comum(h, msg, wp, lp, r)) return r;
    switch (msg) {
        case WM_CREATE:
            g.pagina = h;
            criar_controles();
            g.faixa.mostrar(Tom::NORMAL, tr(L"No recordings in the list"));
            mostrar_botoes();
            DragAcceptFiles(h, TRUE);
            return 0;
        case WM_SIZE: dispor(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_DROPFILES: receber_arrastados((HDROP)wp); return 0;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case ID_ADICIONAR: escolher_arquivos(); break;
                case ID_TIRAR: tirar_da_lista(); break;
                case ID_VIDEOS: ShellExecuteW(principal(), L"open", pasta_de_saida().c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
                case ID_PASTA: mudar_pasta(); break;
                case ID_CONVERTER: convertendo() ? parar() : converter_proxima(); break;
                case ID_IMAGEM:
                case ID_QUALIDADE:
                case ID_TAXA:
                case ID_MAXIMO:
                case ID_CONSUMO:
                    if (HIWORD(wp) == CBN_SELCHANGE) ao_mudar_opcao();
                    break;
            }
            return 0;
        case WM_NOTIFY: {
            const NMHDR& n = *(const NMHDR*)lp;
            if (n.idFrom != ID_LISTA) return 0;
            if (n.code == NM_CUSTOMDRAW) return pintar_lista(*(NMLVCUSTOMDRAW*)lp);
            ao_avisar_da_lista(n);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            g.faixa.pintar(dc, h);
            contornar(dc, h, g.lista);
            EndPaint(h, &ps);
            return 0;
        }
        case WM_APP_ANDAMENTO: ao_andar(*std::unique_ptr<Andamento>((Andamento*)lp)); return 0;
        case WM_APP_TERMINOU: ao_terminar(*std::unique_ptr<dvr::Convertido>((dvr::Convertido*)lp)); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND criar(HWND pai) {
    WNDCLASSEXW wc = {sizeof wc};
    wc.lpfnWndProc = procedimento;
    wc.hInstance = instancia();
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = CLASSE;
    RegisterClassExW(&wc);
    return CreateWindowExW(WS_EX_CONTROLPARENT, CLASSE, L"DVR", WS_CHILD | WS_CLIPCHILDREN | WS_GROUP, 0, 0, 10, 10, pai, nullptr, instancia(),
                           nullptr);
}

}  // namespace pagina_dvr
