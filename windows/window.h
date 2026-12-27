// window.h: what the app window and its pages have in common: the dark theme, the controls, the settings
// in the Windows registry, the log of what happened and the goggles USB network. The theme and the controls
// are in theme.cpp; the frame, with the pages at the top, the network at the bottom and the diagnostics, in
// window.cpp; and each page is a child window, in page_liveview.cpp, page_vtx.cpp and page_dvr.cpp.

#pragma once

#include "language.h"
#include "usb_network.h"

#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <string>

namespace janela {

HINSTANCE instancia();
HWND principal();

// --- Theme (theme.cpp) -----------------------------------------------------------------------

enum class Tom { NORMAL, SUAVE, BOM, ESPERA, RUIM };

struct Cores {
    COLORREF fundo, painel, campo, escolhida, borda, texto, suave, apagado, destaque, no_destaque, bom, espera, ruim;
};

void ler_tema();  // the dark one, or the Windows colors, with high contrast on
bool alto_contraste();
const Cores& cores();
COLORREF cor(Tom t);
HBRUSH pincel(COLORREF c);
void vestir_janela(HWND h);            // the title bar and the controls that already exist
void mudar_escala(HWND h, UINT dpi);   // remakes the fonts, and replaces them in the controls
UINT dpi();
int S(int x);           // from 96 DPI pixels to those of the screen the window is on
int sem_escala(int x);  // and back
HFONT fonte();
HFONT negrito();

HWND controle(HWND pai, const wchar_t* classe, const wchar_t* texto, DWORD estilo, int id = 0, DWORD ex = 0);
// A text. no_painel: over the action strip or the footer, which have another background, on a single line.
HWND rotulo(HWND pai, const wchar_t* texto, Tom tom = Tom::NORMAL, bool no_painel = false);
HWND botao(HWND pai, const wchar_t* texto, int id, bool primario = false);
HWND caixa(HWND pai, const wchar_t* texto, int id, bool ligada);
HWND opcoes(HWND pai, int id);  // the drop-down list
inline bool marcada(HWND h) { return Button_GetCheck(h) == BST_CHECKED; }

void por(HWND h, int x, int y, int w, int a);  // in 96 DPI pixels
// The size of the text changes with the language. Also in 96 DPI pixels, and with the current font size:
int largura_do_botao(HWND h, int minima);             // that of a button, with the room on its sides
int largura_do_rotulo(HWND h);                        // that of a label on a single line
int altura_do_texto(HWND h, int largura, int linha);  // that of a label or a checkbox, with as many lines as it takes
std::wstring texto_de(HWND h);
void escrever(HWND h, const std::wstring& texto);  // only if it changed, so as not to flicker or repeat in the screen reader
void escrever(HWND h, const std::wstring& texto, Tom tom);
void habilitar(HWND h, bool sim);  // without leaving the keyboard focus on a disabled control

// The messages that every page handles the same way: the colors of the controls and the drawing of the buttons.
bool comum(HWND h, UINT msg, WPARAM wp, LPARAM lp, LRESULT& r);
void contornar(HDC dc, HWND pai, HWND filho);  // the border of a list or of a text box

// A tab is a radio button with BS_PUSHLIKE: the name of the page and, after the separator, what is running on it.
inline constexpr wchar_t SEPARADOR[] = L" · ";
int largura_da_aba(HWND h);

// The strip at the bottom of each page: on the left, what is going on, the stats and a detail; on the right,
// the buttons, with the main one last.
struct Faixa {
    static constexpr int ALTURA = 96;
    HWND estado = nullptr, medidas = nullptr, detalhe = nullptr;
    Tom tom = Tom::NORMAL;
    void criar(HWND pai);
    void dispor(int topo, int livre);  // livre: where the buttons start
    void mostrar(Tom t, const std::wstring& texto);
    void pintar(HDC dc, HWND pai) const;
};

std::wstring capitalizar(std::wstring s);
std::wstring numero(double v, int casas);  // with the decimal comma or point of the language
std::wstring tamanho(int w, int h);

// --- Settings, in HKCU\Software\Goggles Utils -----------------------------------------------

bool tem_dword(const wchar_t* nome, DWORD& v);
DWORD ler_dword(const wchar_t* nome, DWORD padrao);
void gravar_dword(const wchar_t* nome, DWORD v);
std::wstring ler_texto(const wchar_t* nome);
void gravar_texto(const wchar_t* nome, const std::wstring& v);
void apagar_ajuste(const wchar_t* nome);

// --- The frame (window.cpp) -----------------------------------------------------------------

// What happened, from any thread. Goes to the diagnostics and to %LOCALAPPDATA%\Goggles Utils\diagnostics.txt.
void registrar(const char* area, std::string texto);

enum class Area { LIVEVIEW, VTX, DVR, DIAGNOSTICO };
inline constexpr int AREAS = 4;

void mostrar_area(Area a);
bool area_visivel(Area a);
void atividade(Area a, const std::wstring& texto, Tom tom);  // on the page's tab; empty: nothing in progress
void tela_cheia(bool sim);                                   // only the page stays, on the whole monitor
bool em_tela_cheia();
void avisar_na_bandeja(const std::wstring& titulo, const std::wstring& texto);  // only with the window in it

std::wstring pasta_dos_videos();  // Videos\Goggles Utils, created the first time

const RedeUsb& rede();
bool mudando_rede();  // the Windows permission or netsh has not finished yet
void configurar_rede();  // through the Windows permission; the result goes to the footer and pagina_liveview::ao_mudar_rede

// What was asked for when opening, or by a second call.
struct Pedido {
    std::string destino;  // of VTX; empty: the previous one
    std::wstring fonte;
    std::string encoder;  // of VTX, nvidia or windows; empty: the one that goes with the card
    bool transmitir = false, parar = false;
    std::string fonte_liveview;  // empty: the one chosen in the window
    bool conectar = false;
    std::wstring lingua;  // only for this run, and only when opening

    // Is there anything to pass on to the app already open? If not, its window just comes to the front.
    bool pede() const { return !destino.empty() || !encoder.empty() || !fonte.empty() || transmitir || parar || !fonte_liveview.empty() || conectar; }
};

}  // namespace janela

// Each page. encerrar waits for whatever is in progress to finish.
namespace pagina_liveview {
HWND criar(HWND pai);
HWND botao_principal();
bool ligado();
bool usando_rede();  // only the DJI source comes over the goggles network
void atender(const janela::Pedido& p);
void ao_mudar_rede(const std::string& erro);  // the request to Windows has finished
void alternar_tela_cheia();
void ao_mudar_tema();  // or the scale of the screen
void encerrar();
}  // namespace pagina_liveview

namespace pagina_vtx {
HWND criar(HWND pai, const std::wstring& fonte_pedida);
bool transmitindo();
bool usando_rede();  // only PC Sim, on Visor or on the N3, receives over the goggles network
void atender(const janela::Pedido& p);
void ao_ativar();      // the window came back to the front, or the pages changed
void ao_mudar_tema();  // or the scale of the screen
void salvar_ajustes();
void encerrar();
}  // namespace pagina_vtx

namespace pagina_dvr {
HWND criar(HWND pai);
bool convertendo();
void encerrar();  // the conversion in progress is lost
std::wstring fila();  // those waiting in the list, one path per line
void receber_fila(const std::wstring& caminhos);
}  // namespace pagina_dvr
