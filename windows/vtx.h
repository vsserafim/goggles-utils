// vtx.h: the VTX engine, which sends a screen or a window of the PC to the goggles: on Goggles 3, to PC Display
// on Tinkerglass or to PC Sim on Visor; on Goggles N3, to PC Sim on Tinkerglass, which speaks the protocol of
// Visor's. The app and the command line share it, and what changes from one target to the other is in
// pcdisplay.h and visor.h.
//
// The screen is captured through Desktop Duplication, and the window through Windows.Graphics.Capture, which
// gets it even behind others. The whole image goes into the 1920 x 1080 frame, centered, scaled down only when
// it does not fit and never scaled up, with black around it. The mouse pointer goes on top, if requested: on a
// screen, drawn by Direct2D where Desktop Duplication says it is; on a window, by Windows.Graphics.Capture
// itself. The H.264 comes out of NVENC with the settings that VisorSim uses or, on a card without it, out of the
// encoder that its driver offers through Windows (encoder_mf.h, experimental). It goes out on a clock of its own:
// one frame per period, repeating the image when it has not changed, like VisorSim's "repeat frames". The clock is
// the monitor's vblank when its refresh rate is a multiple of the sending rate, and a high-resolution timer when it
// is not.

#pragma once

#include "encoder.h"
#include "encoder_mf.h"
#include "pcdisplay.h"
#include "visor.h"

#include <unknwn.h>
#include <inspectable.h>
#include <mmsystem.h>
#include <avrt.h>
#include <d3d11_4.h>
#include <dxgi1_2.h>
#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wrl/client.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Metadata.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>

#include <algorithm>
#include <cctype>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "nvenc/nvEncodeAPI.h"
#include "resources.h"

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowsapp.lib")

using Microsoft::WRL::ComPtr;

inline const char* VERSION = GOGGLES_UTILS_VERSAO;

// --- The sending clock ----------------------------------------------------------------------

// How many monitor vblanks per frame sent, or 0 if the monitor's refresh rate is not a multiple of the sending
// rate, and the clock has to be the timer.
inline int divisor_vblank(int hz, int fps) {
    if (hz <= 0 || fps <= 0 || hz % fps) return 0;
    return hz / fps;
}

// The timer grid: tick k falls at t0 + k * periodo. If the tick is already more than one period late, the grid
// moves on to the next one that has not passed yet, and the ones left behind count as skipped; nothing is sent
// in a burst to catch up.
inline int64_t tique_seguinte(double t0, double periodo, int64_t k, double instante, int64_t& pulados) {
    pulados = 0;
    if (instante > t0 + (k + 1) * periodo) {
        int64_t novo = (int64_t)std::ceil((instante - t0) / periodo);
        pulados = novo - k;
        return novo;
    }
    return k;
}

// Waits for the next timer tick: the Windows high-resolution timer sleeps until ~1 ms before it, and the rest
// is spent checking the clock.
struct Temporizador {
    HANDLE h = nullptr;
    double t0 = 0, periodo = 0;
    int64_t k = 0;

    void iniciar(int fps) {
        if (!h) h = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!h) h = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        periodo = 1.0 / fps;
        t0 = agora();
        k = 0;
    }
    // Returns how late the tick is, in s, and how many were skipped.
    double esperar(int64_t& pulados) {
        k = tique_seguinte(t0, periodo, k, agora(), pulados);
        const double alvo = t0 + k * periodo;
        double falta = alvo - agora();
        if (falta > 0.0015) {
            LARGE_INTEGER quando;
            quando.QuadPart = -(LONGLONG)((falta - 0.001) * 1e7);
            SetWaitableTimerEx(h, &quando, 0, nullptr, nullptr, nullptr, 0);
            WaitForSingleObject(h, 1000);
        }
        while (agora() < alvo) YieldProcessor();
        k++;
        return agora() - alvo;
    }
    ~Temporizador() {
        if (h) CloseHandle(h);
    }
};

// --- Fit into the frame ---------------------------------------------------------------------

// Where the w x h image goes in the 1920 x 1080 frame: whole, centered, scaled down only when it does not fit,
// and never scaled up; the rest stays black. The corner lands on an even pixel, because of the 4:2:0 of H.264.
inline RECT encaixe(int w, int h) {
    if (w <= 0 || h <= 0) return {0, 0, 0, 0};
    const double s = std::min({1.0, double(LARGURA) / w, double(ALTURA) / h});
    const int ew = std::clamp(s < 1 ? (int)std::lround(w * s) : w, 1, LARGURA);
    const int eh = std::clamp(s < 1 ? (int)std::lround(h * s) : h, 1, ALTURA);
    const int x = ((LARGURA - ew) / 2) & ~1, y = ((ALTURA - eh) / 2) & ~1;
    return {x, y, x + ew, y + eh};
}

inline std::string descrever_encaixe(int w, int h) {
    const RECT r = encaixe(w, h);
    const int ew = r.right - r.left, eh = r.bottom - r.top;
    if (ew == LARGURA && eh == ALTURA)
        // i18n: the size of the image of a screen or window, and how it goes into the frame sent to the goggles
        return w == LARGURA && h == ALTURA ? formatar(tr("%d × %d: fills the whole frame"), w, h)
                                           : formatar(tr("%d × %d: scaled down to %d × %d, fills the whole frame"), w, h, LARGURA, ALTURA);
    // i18n: goes at the end of "1280 × 720: full size, centered, %s"
    const char* preto = ew == LARGURA ? tr("with black above and below") : eh == ALTURA ? tr("with black on the sides") : tr("with black all around");
    // i18n: the size of an image, and "with black all around" or the like
    if (ew == w && eh == h) return formatar(tr("%d × %d: full size, centered, %s"), w, h, preto);
    return formatar(tr("%d × %d: scaled down to %d × %d, centered, %s"), w, h, ew, eh, preto);
}

// --- The mouse pointer ----------------------------------------------------------------------
//
// On a screen, Desktop Duplication delivers the pointer apart from the image: the position at each movement and
// the shape when it changes, and VTX draws it on the final frame, following the fit. On a window,
// Windows.Graphics.Capture draws it on the image itself.

// The shape of the pointer as two premultiplied BGRA images, of largura x altura: the color, drawn over the
// screen, and the one of what is inverted underneath, opaque where it inverts.
struct FormaCursor {
    int largura = 0, altura = 0;
    std::vector<uint32_t> cor, inverter;  // inverter empty: nothing is inverted
};

// The three DXGI shapes. The monochrome one has the AND mask on top of the XOR one, one bit per pixel, the
// highest on the left, and Height is twice the height: AND 0 and XOR 0 gives black, AND 0 and XOR 1 white, AND
// 1 and XOR 0 leaves the screen as it is, and AND 1 and XOR 1 inverts it. The color one is BGRA with alpha,
// which is premultiplied here. In the masked color one, alpha 0 puts the color in place of the screen, and
// alpha 0xFF does the XOR of the color with the screen, which here becomes an inversion where the color is not
// black: it is exact only with white, and approximate with any other color. A shape of an unknown type, or
// shorter than the size it claims, comes out empty.
inline FormaCursor converter_cursor(const DXGI_OUTDUPL_POINTER_SHAPE_INFO& info, const std::vector<uint8_t>& dados) {
    FormaCursor f;
    const bool mono = info.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME;
    const bool mascara = info.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR;
    if (!mono && !mascara && info.Type != DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR) return f;
    const size_t w = info.Width, h = mono ? info.Height / 2 : info.Height, pitch = info.Pitch;
    if (!w || !h || pitch < (mono ? (w + 7) / 8 : w * 4) || dados.size() < pitch * (mono ? 2 * h : h)) return f;
    f.largura = (int)w;
    f.altura = (int)h;
    f.cor.assign(w * h, 0);
    std::vector<uint32_t> inverter(w * h, 0);
    bool inverte = false;
    for (size_t y = 0; y < h; y++) {
        const uint8_t* linha = dados.data() + y * pitch;
        for (size_t x = 0; x < w; x++) {
            uint32_t& cor = f.cor[y * w + x];
            if (mono) {
                const int bit = 7 - (int)(x % 8);
                const bool e = (linha[x / 8] >> bit) & 1, ou = (linha[h * pitch + x / 8] >> bit) & 1;
                if (!e)
                    cor = ou ? 0xffffffffu : 0xff000000u;
                else if (ou)
                    inverter[y * w + x] = 0xffffffffu, inverte = true;
                continue;
            }
            uint32_t p;
            memcpy(&p, linha + x * 4, 4);
            const uint32_t alfa = p >> 24, rgb = p & 0xffffffu;
            if (mascara) {
                if (!alfa)
                    cor = 0xff000000u | rgb;
                else if (rgb)
                    inverter[y * w + x] = 0xffffffffu, inverte = true;
                continue;
            }
            cor = alfa << 24;
            for (int k = 0; k < 24; k += 8) cor |= ((((p >> k) & 0xffu) * alfa + 127) / 255) << k;
        }
    }
    if (inverte) f.inverter = std::move(inverter);
    return f;
}

// The pointer of the screen, as Desktop Duplication last gave it.
struct Cursor {
    bool visivel = false;  // also false with the pointer on another screen
    int x = 0, y = 0;      // the corner of the shape, on the image of the screen
    FormaCursor forma;
    uint64_t versao = 0;   // goes up with each new shape
};

struct NoQuadro {
    double x, y, escala_x, escala_y;
};

// Where the point (x, y) of the w x h image lands in the frame, and at what scale it goes, following the fit.
inline NoQuadro mapear_no_quadro(int w, int h, double x, double y) {
    if (w <= 0 || h <= 0) return {0, 0, 0, 0};
    const RECT d = encaixe(w, h);
    const double ex = double(d.right - d.left) / w, ey = double(d.bottom - d.top) / h;
    return {d.left + x * ex, d.top + y * ey, ex, ey};
}

// --- The sources: monitors and windows ------------------------------------------------------

struct Fonte {
    enum Tipo { NENHUMA, TELA, JANELA, PADRAO };
    Tipo tipo = NENHUMA;
    int monitor = 0;          // the output of graphics card 0, as DXGI numbers it
    HWND janela = nullptr;
    bool so_conteudo = true;  // the window without the title bar and the borders
};

struct Monitor {
    std::wstring dispositivo;  // \\.\DISPLAYn
    std::wstring nome;         // the monitor's own, from the EDID, or empty
    RECT area;
    int hz;
    bool principal;
};

// The name the monitor gives itself (the one in the EDID), from the Windows display configuration.
inline std::wstring nome_do_monitor(const std::wstring& dispositivo) {
    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) != ERROR_SUCCESS) return L"";
    std::vector<DISPLAYCONFIG_PATH_INFO> caminhos(np);
    std::vector<DISPLAYCONFIG_MODE_INFO> modos(nm);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, caminhos.data(), &nm, modos.data(), nullptr) != ERROR_SUCCESS) return L"";
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME origem = {};
        origem.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        origem.header.size = sizeof origem;
        origem.header.adapterId = caminhos[i].sourceInfo.adapterId;
        origem.header.id = caminhos[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&origem.header) != ERROR_SUCCESS || dispositivo != origem.viewGdiDeviceName) continue;
        DISPLAYCONFIG_TARGET_DEVICE_NAME alvo = {};
        alvo.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        alvo.header.size = sizeof alvo;
        alvo.header.adapterId = caminhos[i].targetInfo.adapterId;
        alvo.header.id = caminhos[i].targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&alvo.header) == ERROR_SUCCESS) return alvo.monitorFriendlyDeviceName;
    }
    return L"";
}

inline bool listar_monitores(std::wstring& nome_placa, std::vector<Monitor>& lista) {
    ComPtr<IDXGIFactory1> f;
    ComPtr<IDXGIAdapter1> placa;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) || FAILED(f->EnumAdapters1(0, &placa))) return false;
    DXGI_ADAPTER_DESC1 ad;
    placa->GetDesc1(&ad);
    nome_placa = ad.Description;
    for (UINT i = 0;; i++) {
        ComPtr<IDXGIOutput> o;
        if (placa->EnumOutputs(i, &o) == DXGI_ERROR_NOT_FOUND) break;
        DXGI_OUTPUT_DESC d;
        o->GetDesc(&d);
        DEVMODEW dm = {};
        dm.dmSize = sizeof dm;
        EnumDisplaySettingsW(d.DeviceName, ENUM_CURRENT_SETTINGS, &dm);
        MONITORINFO mi = {sizeof mi};
        GetMonitorInfoW(d.Monitor, &mi);
        lista.push_back({d.DeviceName, nome_do_monitor(d.DeviceName), d.DesktopCoordinates, (int)dm.dmDisplayFrequency,
                         (mi.dwFlags & MONITORINFOF_PRIMARY) != 0});
    }
    return true;
}

struct JanelaVisivel {
    HWND h;
    std::wstring titulo, programa;
    int largura, altura;
    bool minimizada;
};

inline std::wstring titulo_da_janela(HWND h) {
    wchar_t t[512] = {};
    GetWindowTextW(h, t, 512);
    return t;
}

inline std::wstring programa_da_janela(HWND h) {
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) return L"";
    wchar_t caminho[1024];
    DWORD n = 1024;
    std::wstring r;
    if (QueryFullProcessImageNameW(p, 0, caminho, &n)) {
        r = caminho;
        r = r.substr(r.find_last_of(L"\\/") + 1);
    }
    CloseHandle(p);
    return r;
}

// The area the capture sends: the contents, without the window frame, or the whole window, as the DWM draws it
// (without the shadow). In physical pixels, because the process declares per-monitor DPI.
inline bool area_da_janela(HWND h, bool so_conteudo, RECT& r) {
    if (so_conteudo) {
        RECT c;
        if (!GetClientRect(h, &c)) return false;
        POINT a = {0, 0}, b = {c.right, c.bottom};
        if (!ClientToScreen(h, &a) || !ClientToScreen(h, &b)) return false;
        r = {a.x, a.y, b.x, b.y};
    } else if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) {
        return false;
    }
    return r.right > r.left && r.bottom > r.top;
}

inline bool janela_listavel(HWND h, HWND ignorar) {
    if (h == ignorar || !IsWindowVisible(h) || GetAncestor(h, GA_ROOT) != h) return false;
    const LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
    if (!(ex & WS_EX_APPWINDOW) && ((ex & WS_EX_TOOLWINDOW) || (ex & WS_EX_NOACTIVATE) || GetWindow(h, GW_OWNER))) return false;
    DWORD escondida = 0;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &escondida, sizeof escondida);
    if (escondida || GetWindowTextLengthW(h) == 0) return false;
    wchar_t classe[64] = {};
    GetClassNameW(h, classe, 64);
    return wcscmp(classe, L"Progman") && wcscmp(classe, L"WorkerW") && wcscmp(classe, L"Shell_TrayWnd");
}

// The windows that can be sent, sorted by program and title.
inline std::vector<JanelaVisivel> listar_janelas(bool so_conteudo, HWND ignorar = nullptr) {
    std::vector<HWND> todas;
    EnumWindows([](HWND h, LPARAM l) -> BOOL {
        ((std::vector<HWND>*)l)->push_back(h);
        return TRUE;
    }, (LPARAM)&todas);
    std::vector<JanelaVisivel> r;
    for (HWND h : todas) {
        if (!janela_listavel(h, ignorar)) continue;
        JanelaVisivel j = {h, titulo_da_janela(h), programa_da_janela(h), 0, 0, IsIconic(h) != FALSE};
        RECT a;
        if (!j.minimizada && area_da_janela(h, so_conteudo, a)) {
            j.largura = a.right - a.left;
            j.altura = a.bottom - a.top;
        }
        r.push_back(j);
    }
    std::sort(r.begin(), r.end(), [](const JanelaVisivel& a, const JanelaVisivel& b) {
        const int c = _wcsicmp(a.programa.c_str(), b.programa.c_str());
        return c ? c < 0 : _wcsicmp(a.titulo.c_str(), b.titulo.c_str()) < 0;
    });
    return r;
}

inline std::string descrever_fonte(const Fonte& f) {
    switch (f.tipo) {
        case Fonte::TELA: {
            std::wstring placa;
            std::vector<Monitor> ms;
            listar_monitores(placa, ms);
            if (f.monitor < 0 || f.monitor >= (int)ms.size()) return formatar(tr("screen %d"), f.monitor + 1);
            const Monitor& m = ms[f.monitor];
            const std::string nome = utf8(m.nome.empty() ? m.dispositivo : m.nome + L", " + m.dispositivo);
            return formatar(tr("screen %d (%s), %ld × %ld at %d Hz"), f.monitor + 1, nome.c_str(), m.area.right - m.area.left,
                            m.area.bottom - m.area.top, m.hz);
        }
        case Fonte::JANELA:
            // Without its title: this goes to the log, and a title may have the name of a document.
            // i18n: %s is the program that owns the window, like Liftoff.exe
            return formatar(f.so_conteudo ? tr("window of %s, content only") : tr("window of %s, with the frame"),
                            utf8(programa_da_janela(f.janela)).c_str());
        case Fonte::PADRAO: return tr("test pattern");
        default: return tr("no source: black");
    }
}

// --- What is drawn over the final frame, by Direct2D -----------------------------------------
//
// The mouse pointer of the screen and the stats, in the top left corner, on the same D3D11 device and in the
// same queue, before the encoder. Direct2D only opens on the first drawing; if it does not open, the sending goes on
// with nothing on top.

// The text of the stats: the size, in frame pixels, and the color, as 0xRRGGBB.
constexpr int TAMANHO_MEDIDAS_PADRAO = 28, TAMANHO_MEDIDAS_MIN = 12, TAMANHO_MEDIDAS_MAX = 120;
constexpr uint32_t COR_MEDIDAS_PADRAO = 0xffffff;
struct EstiloTexto {
    int tamanho = TAMANHO_MEDIDAS_PADRAO;
    uint32_t cor = COR_MEDIDAS_PADRAO;
};

struct Sobreposicao {
    ComPtr<ID2D1Factory1> fabrica;
    ComPtr<ID2D1DeviceContext> d2d;
    ComPtr<ID2D1Bitmap1> alvo;  // the final frame
    ComPtr<ID2D1Bitmap1> cursor_cor, cursor_inverter;
    uint64_t versao_cursor = 0;
    ComPtr<IDWriteFactory> escrita;
    ComPtr<IDWriteTextFormat> formato;  // remade only when the size changes
    ComPtr<IDWriteTextLayout> texto;    // remade only when the text or the size changes
    std::wstring texto_feito;
    int tamanho_feito = 0;
    uint32_t cor_feita = COR_MEDIDAS_PADRAO;
    ComPtr<ID2D1SolidColorBrush> tinta, fundo;
    int estado = 0;  // 0 not opened yet, 1 open, -1 failed

    bool abrir(ID3D11Device* dev, ID3D11Texture2D* quadro, std::string& erro) {
        D2D1_FACTORY_OPTIONS op = {};
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<ID2D1Device> d2dev;
        ComPtr<IDXGISurface> superficie;
        HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory1), &op, (void**)fabrica.GetAddressOf());
        if (SUCCEEDED(hr)) hr = dev->QueryInterface(IID_PPV_ARGS(&dxgi));
        if (SUCCEEDED(hr)) hr = fabrica->CreateDevice(dxgi.Get(), &d2dev);
        if (SUCCEEDED(hr)) hr = d2dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2d);
        if (SUCCEEDED(hr)) hr = quadro->QueryInterface(IID_PPV_ARGS(&superficie));
        if (SUCCEEDED(hr))
            hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)escrita.GetAddressOf());
        if (SUCCEEDED(hr)) hr = d2d->CreateSolidColorBrush(D2D1::ColorF(cor_feita), &tinta);
        if (SUCCEEDED(hr)) hr = d2d->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 0.6f), &fundo);
        if (SUCCEEDED(hr)) {
            // Without the alpha of the frame, which the capture does not always leave opaque: the inversion
            // counts on it being 1.
            const D2D1_BITMAP_PROPERTIES1 p =
                D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96);
            hr = d2d->CreateBitmapFromDxgiSurface(superficie.Get(), &p, &alvo);
        }
        if (FAILED(hr)) {
            erro = formatar(tr("Direct2D did not open on the graphics card (%s): the mouse pointer and the stats will not reach the goggles"),
                            hex_hr(hr).c_str());
            return false;
        }
        d2d->SetTarget(alvo.Get());
        d2d->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
        d2d->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);  // without ClearType, which 4:2:0 blurs
        return true;
    }

    ComPtr<ID2D1Bitmap1> imagem(const std::vector<uint32_t>& pixels, int w, int h) {
        ComPtr<ID2D1Bitmap1> b;
        const D2D1_BITMAP_PROPERTIES1 p =
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
        if (pixels.empty() || FAILED(d2d->CreateBitmap(D2D1::SizeU((UINT32)w, (UINT32)h), pixels.data(), (UINT32)w * 4, &p, &b)))
            b.Reset();
        return b;
    }

    // The pointer on the image of largura x altura, placed at destino in the frame, and clipped to it, so as
    // not to go over the black around it. When the image is scaled down, the pointer is scaled down with it.
    void desenhar_cursor(const Cursor& c, int largura, int altura, const RECT& destino) {
        if (c.versao != versao_cursor) {
            versao_cursor = c.versao;
            cursor_cor = imagem(c.forma.cor, c.forma.largura, c.forma.altura);
            cursor_inverter = imagem(c.forma.inverter, c.forma.largura, c.forma.altura);
        }
        const NoQuadro q = mapear_no_quadro(largura, altura, c.x, c.y);
        const D2D1_INTERPOLATION_MODE modo =
            q.escala_x < 1 || q.escala_y < 1 ? D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC : D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR;
        d2d->PushAxisAlignedClip(D2D1::RectF((float)destino.left, (float)destino.top, (float)destino.right, (float)destino.bottom),
                                 D2D1_ANTIALIAS_MODE_ALIASED);
        d2d->SetTransform(D2D1::Matrix3x2F::Scale((float)q.escala_x, (float)q.escala_y) *
                          D2D1::Matrix3x2F::Translation((float)q.x, (float)q.y));
        if (cursor_cor) d2d->DrawImage(cursor_cor.Get(), modo, D2D1_COMPOSITE_MODE_SOURCE_OVER);
        if (cursor_inverter) d2d->DrawImage(cursor_inverter.Get(), modo, D2D1_COMPOSITE_MODE_MASK_INVERT);
        d2d->SetTransform(D2D1::Matrix3x2F::Identity());
        d2d->PopAxisAlignedClip();
    }

    // The text, one line below the other, in a 60 % black box with rounded corners, in the top left corner of
    // the frame. The padding and the corners grow with the size.
    void desenhar_texto(const std::wstring& t, EstiloTexto e) {
        if (e.tamanho != tamanho_feito) {
            tamanho_feito = e.tamanho;
            formato.Reset();
            texto_feito.clear();
            escrita->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, (float)e.tamanho, L"pt-BR", &formato);
        }
        if (!formato) return;
        if (t != texto_feito) {
            texto_feito = t;
            texto.Reset();
            escrita->CreateTextLayout(t.c_str(), (UINT32)t.size(), formato.Get(), (float)LARGURA, (float)ALTURA, &texto);
        }
        if (!texto) return;
        if (e.cor != cor_feita) {
            cor_feita = e.cor;
            tinta->SetColor(D2D1::ColorF(e.cor));
        }
        DWRITE_TEXT_METRICS m = {};
        texto->GetMetrics(&m);
        const float k = e.tamanho / 28.0f, x = 24, y = 24, folga_x = 10 * k, folga_y = 6 * k, raio = 8 * k;
        d2d->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(x, y, x + m.width + 2 * folga_x, y + m.height + 2 * folga_y), raio, raio), fundo.Get());
        d2d->DrawTextLayout(D2D1::Point2F(x + folga_x - m.left, y + folga_y - m.top), texto.Get(), tinta.Get());
    }

    // With nothing to draw, it does not touch the frame. If Direct2D fails, it puts the reason in erro once,
    // and draws nothing more.
    void desenhar(ID3D11Device* dev, ID3D11Texture2D* quadro, const Cursor* c, int largura, int altura, const RECT& destino,
                  const std::wstring& t, EstiloTexto e, std::string& erro) {
        const bool com_cursor = c && c->visivel && c->forma.largura > 0 && largura > 0 && altura > 0;
        if (!com_cursor && t.empty()) return;
        if (estado == 0) estado = abrir(dev, quadro, erro) ? 1 : -1;
        if (estado < 0) return;
        d2d->BeginDraw();
        if (com_cursor) desenhar_cursor(*c, largura, altura, destino);
        if (!t.empty()) desenhar_texto(t, e);
        const HRESULT hr = d2d->EndDraw();
        if (FAILED(hr)) {
            erro = formatar(tr("Direct2D failed (%s): the mouse pointer and the stats no longer reach the goggles"), hex_hr(hr).c_str());
            estado = -1;
        }
    }
};

// --- The graphics card: the 1920 x 1080 frame and the composition into it -------------------

struct Placa {
    ComPtr<IDXGIAdapter1> adaptador;
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<ID3D11DeviceContext1> ctx1;
    ComPtr<ID3D11Texture2D> quadro;       // 1920 x 1080 BGRA: the image of the source, repeated when it does not change
    ComPtr<ID3D11RenderTargetView> alvo;  // to clear it, and for the test pattern
    // The frame that goes to the encoder: the copy of quadro at each tick, with what is drawn on top only in it, so
    // that nothing leaves a trail in the frame that is repeated.
    ComPtr<ID3D11Texture2D> quadro_final;
    Sobreposicao sobre;
    // The scaling down, in the D3D11 video processor, when the image does not fit.
    ComPtr<ID3D11VideoDevice> vdev;
    ComPtr<ID3D11VideoContext> vctx;
    ComPtr<ID3D11VideoProcessorEnumerator> venum;
    ComPtr<ID3D11VideoProcessor> vp;
    ComPtr<ID3D11Texture2D> entrada;      // a copy the size of the image, only when scaling down
    ComPtr<ID3D11VideoProcessorInputView> ventrada;
    ComPtr<ID3D11VideoProcessorOutputView> vsaida;
    int largura = -1, altura = -1;        // of the last image composed
    RECT destino = {};
    bool reduz = false, geometria_nova = false;
    std::string erro;                     // of the last composition that failed
    HRESULT prioridade_gpu = E_FAIL;

    bool iniciar(std::string& e) {
        ComPtr<IDXGIFactory1> f;
        if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) || FAILED(f->EnumAdapters1(0, &adaptador))) {
            e = tr("no graphics card found through DXGI");
            return false;
        }
        D3D_FEATURE_LEVEL niveis[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
        HRESULT hr = D3D11CreateDevice(adaptador.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                                       D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, niveis, 2,
                                       D3D11_SDK_VERSION, &dev, nullptr, &ctx);
        if (FAILED(hr)) {
            e = formatar(tr("D3D11 did not open on the graphics card (%s)"), hex_hr(hr).c_str());
            return false;
        }
        ctx.As(&ctx1);
        // The window capture uses the device on another thread, when it recreates the frame pool.
        ComPtr<ID3D11Multithread> mt;
        if (SUCCEEDED(ctx.As(&mt))) mt->SetMultithreadProtected(TRUE);
        // So that the copy of the screen does not wait behind the game in the card's queue; without the
        // privilege, nothing changes.
        ComPtr<IDXGIDevice> dd;
        prioridade_gpu = SUCCEEDED(dev.As(&dd)) ? dd->SetGPUThreadPriority(7) : E_NOINTERFACE;
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = LARGURA;
        td.Height = ALTURA;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &quadro)) || FAILED(dev->CreateRenderTargetView(quadro.Get(), nullptr, &alvo)) ||
            FAILED(dev->CreateTexture2D(&td, nullptr, &quadro_final))) {
            e = tr("the frame texture was not created");
            return false;
        }
        limpar();
        return true;
    }

    // The frame of each tick, in quadro_final, which goes to the encoder, with the pointer of the screen and the text
    // of the stats on top, when there are any.
    void finalizar(const Cursor* cursor, const std::wstring& texto, EstiloTexto estilo) {
        ctx->CopyResource(quadro_final.Get(), quadro.Get());
        sobre.desenhar(dev.Get(), quadro_final.Get(), cursor, largura, altura, destino, texto, estilo, erro);
    }

    void limpar() {
        const float preto[4] = {0, 0, 0, 1};
        ctx->ClearRenderTargetView(alvo.Get(), preto);
    }

    // The next image starts the geometry over: clears the frame and redoes the scaling down if needed.
    void esquecer() {
        largura = altura = -1;
        limpar();
    }

    // Puts the box of the source texture in the frame, following the fit.
    bool compor(ID3D11Texture2D* origem, D3D11_BOX caixa) {
        D3D11_TEXTURE2D_DESC d;
        origem->GetDesc(&d);
        caixa.right = std::min<UINT>(caixa.right, d.Width);
        caixa.bottom = std::min<UINT>(caixa.bottom, d.Height);
        caixa.front = 0;
        caixa.back = 1;
        if (caixa.right <= caixa.left || caixa.bottom <= caixa.top) return false;
        const int w = (int)(caixa.right - caixa.left), h = (int)(caixa.bottom - caixa.top);
        if (w != largura || h != altura) {
            largura = w;
            altura = h;
            destino = encaixe(w, h);
            reduz = destino.right - destino.left != w || destino.bottom - destino.top != h;
            geometria_nova = true;
            limpar();
            if (reduz && !configurar_reducao(w, h)) {
                largura = altura = -1;
                return false;
            }
        }
        if (!reduz) {
            ctx->CopySubresourceRegion(quadro.Get(), 0, (UINT)destino.left, (UINT)destino.top, 0, origem, 0, &caixa);
        } else {
            ctx->CopySubresourceRegion(entrada.Get(), 0, 0, 0, 0, origem, 0, &caixa);
            D3D11_VIDEO_PROCESSOR_STREAM st = {};
            st.Enable = TRUE;
            st.pInputSurface = ventrada.Get();
            vctx->VideoProcessorBlt(vp.Get(), vsaida.Get(), 0, 1, &st);
        }
        return true;
    }

    bool configurar_reducao(int w, int h) {
        venum.Reset();
        vp.Reset();
        entrada.Reset();
        ventrada.Reset();
        vsaida.Reset();
        if (!vdev && (FAILED(dev.As(&vdev)) || FAILED(ctx.As(&vctx)))) {
            erro = tr("no D3D11 video processor to scale the image down");
            return false;
        }
        D3D11_VIDEO_PROCESSOR_CONTENT_DESC cd = {};
        cd.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
        cd.InputFrameRate = {60, 1};
        cd.InputWidth = (UINT)w;
        cd.InputHeight = (UINT)h;
        cd.OutputFrameRate = {60, 1};
        cd.OutputWidth = LARGURA;
        cd.OutputHeight = ALTURA;
        cd.Usage = D3D11_VIDEO_USAGE_OPTIMAL_SPEED;
        UINT suporte = 0;
        if (FAILED(vdev->CreateVideoProcessorEnumerator(&cd, &venum)) ||
            FAILED(venum->CheckVideoProcessorFormat(DXGI_FORMAT_B8G8R8A8_UNORM, &suporte)) ||
            !(suporte & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT) || !(suporte & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_OUTPUT) ||
            FAILED(vdev->CreateVideoProcessor(venum.Get(), 0, &vp))) {
            erro = formatar(tr("the video processor does not scale down %d × %d BGRA on this graphics card"), w, h);
            return false;
        }
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = (UINT)w;
        td.Height = (UINT)h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv = {};
        iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov = {};
        ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &entrada)) ||
            FAILED(vdev->CreateVideoProcessorInputView(entrada.Get(), venum.Get(), &iv, &ventrada)) ||
            FAILED(vdev->CreateVideoProcessorOutputView(quadro.Get(), venum.Get(), &ov, &vsaida))) {
            erro = tr("the video processor views were not created");
            return false;
        }
        vctx->VideoProcessorSetStreamFrameFormat(vp.Get(), 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE);
        vctx->VideoProcessorSetStreamAutoProcessingMode(vp.Get(), 0, FALSE);
        D3D11_VIDEO_PROCESSOR_COLOR_SPACE cor = {};  // RGB from 0 to 255 at the input and at the output
        vctx->VideoProcessorSetStreamColorSpace(vp.Get(), 0, &cor);
        vctx->VideoProcessorSetOutputColorSpace(vp.Get(), &cor);
        D3D11_VIDEO_COLOR preto = {};
        preto.RGBA.A = 1.0f;
        vctx->VideoProcessorSetOutputBackgroundColor(vp.Get(), FALSE, &preto);
        RECT origem = {0, 0, w, h}, tudo = {0, 0, LARGURA, ALTURA};
        vctx->VideoProcessorSetStreamSourceRect(vp.Get(), 0, TRUE, &origem);
        vctx->VideoProcessorSetStreamDestRect(vp.Get(), 0, TRUE, &destino);
        vctx->VideoProcessorSetOutputTargetRect(vp.Get(), TRUE, &tudo);
        return true;
    }

    // The test pattern: a white bar that crosses the screen in ~2 s, moving by the same amount each frame, and
    // a square that alternates each frame. A frame lost or repeated on the goggles shows up as a jerk of the bar.
    void desenhar_padrao(uint64_t k, int fps) {
        const float fundo[4] = {0.12f, 0.12f, 0.12f, 1}, branco[4] = {1, 1, 1, 1}, vermelho[4] = {0.9f, 0.1f, 0.1f, 1};
        ctx1->ClearView(alvo.Get(), fundo, nullptr, 0);
        const int passo = std::max(1, (int)std::lround(LARGURA / (2.0 * fps)));
        const int x = (int)((k * (uint64_t)passo) % LARGURA);
        const D3D11_RECT barra = {x, 0, std::min(x + 64, LARGURA), ALTURA};
        ctx1->ClearView(alvo.Get(), branco, &barra, 1);
        const D3D11_RECT quadrado = {32, 32, 160, 160};
        ctx1->ClearView(alvo.Get(), (k & 1) ? vermelho : fundo, &quadrado, 1);
    }
};

// --- Screen capture, through Desktop Duplication --------------------------------------------

struct CapturaTela {
    ComPtr<IDXGIOutput1> saida;
    ComPtr<IDXGIOutputDuplication> dup;
    int hz = 0;
    Cursor cursor;
    std::vector<uint8_t> forma;  // the pointer's, as DXGI delivers it
    // Counts the shapes of all the screens, so that the version does not repeat when the screen is switched,
    // and the drawing does not keep the shape of the other one.
    inline static std::atomic<uint64_t> formas{0};

    bool iniciar(Placa& p, int monitor, std::string& erro) {
        ComPtr<IDXGIOutput> o;
        if (FAILED(p.adaptador->EnumOutputs((UINT)monitor, &o)) || FAILED(o.As(&saida))) {
            erro = formatar(tr("there is no screen %d on graphics card 0"), monitor + 1);
            return false;
        }
        DXGI_OUTPUT_DESC d;
        saida->GetDesc(&d);
        DEVMODEW dm = {};
        dm.dmSize = sizeof dm;
        EnumDisplaySettingsW(d.DeviceName, ENUM_CURRENT_SETTINGS, &dm);
        hz = (int)dm.dmDisplayFrequency;
        const HRESULT hr = saida->DuplicateOutput(p.dev.Get(), &dup);
        if (FAILED(hr)) {
            erro = hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE ? tr("Windows refused the duplication: other programs are capturing this screen")
                 : hr == E_ACCESSDENIED ? tr("Windows refused the duplication: secure desktop (UAC or lock screen)")
                                        : formatar(tr("the screen duplication failed (%s)"), hex_hr(hr).c_str());
            return false;
        }
        return true;
    }

    // The position of the pointer comes when the mouse moves, and the shape, when it changes.
    void ler_cursor(const DXGI_OUTDUPL_FRAME_INFO& info) {
        if (info.LastMouseUpdateTime.QuadPart == 0) return;
        cursor.visivel = info.PointerPosition.Visible != FALSE;
        cursor.x = info.PointerPosition.Position.x;
        cursor.y = info.PointerPosition.Position.y;
        if (info.PointerShapeBufferSize == 0) return;
        forma.resize(info.PointerShapeBufferSize);
        UINT n = 0;
        DXGI_OUTDUPL_POINTER_SHAPE_INFO si = {};
        if (FAILED(dup->GetFramePointerShape((UINT)forma.size(), forma.data(), &n, &si))) return;
        forma.resize(n);
        cursor.forma = converter_cursor(si, forma);
        cursor.versao = ++formas;
    }

    // 1 new image in the frame; 0 the screen did not change; -1 the duplication dropped, and is redone on the
    // next call. The pointer alone having moved does not count as a new image.
    int pegar(Placa& p) {
        if (!dup && FAILED(saida->DuplicateOutput(p.dev.Get(), &dup))) {
            dup.Reset();
            return -1;
        }
        DXGI_OUTDUPL_FRAME_INFO info;
        ComPtr<IDXGIResource> r;
        HRESULT hr = dup->AcquireNextFrame(0, &info, &r);
        if (hr == DXGI_ERROR_WAIT_TIMEOUT) return 0;
        if (FAILED(hr)) {
            dup.Reset();
            return -1;
        }
        int nova = 0;
        if (info.LastPresentTime.QuadPart != 0) {  // zero when only the cursor moved
            ComPtr<ID3D11Texture2D> t;
            if (SUCCEEDED(r.As(&t))) {
                D3D11_TEXTURE2D_DESC d;
                t->GetDesc(&d);
                if (p.compor(t.Get(), {0, 0, 0, d.Width, d.Height, 1})) nova = 1;
            }
        }
        ler_cursor(info);
        dup->ReleaseFrame();
        return nova;
    }
};

// --- Window capture, through Windows.Graphics.Capture ----------------------------------------
//
// The frame pool is the free-threaded one: Windows delivers each new frame on a thread of its own, which keeps
// only the latest, and the sending loop picks it up at the tick. On Windows 10 the capture draws a yellow
// border around the window, on the PC screen; it does not go to the goggles.

namespace wgc = winrt::Windows::Graphics::Capture;

struct CapturaJanela {
    struct Comum {  // what the thread of the frames and the sending loop share
        std::mutex m;
        wgc::Direct3D11CaptureFrame ultimo{nullptr};
        winrt::Windows::Graphics::SizeInt32 tamanho{0, 0};
        winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice d3d{nullptr};
        std::atomic<bool> fechou{false};
    };
    std::shared_ptr<Comum> c = std::make_shared<Comum>();
    HWND janela = nullptr;
    bool so_conteudo = true;
    wgc::GraphicsCaptureItem item{nullptr};
    wgc::Direct3D11CaptureFramePool pool{nullptr};
    wgc::GraphicsCaptureSession sessao{nullptr};
    winrt::event_token tk_chegou{}, tk_fechou{};
    bool controla_cursor = false;  // this Windows turns the pointer on and off in the capture
    bool cursor_ligado = true;     // how the session is; Windows draws it by default

    ~CapturaJanela() { parar(); }

    // Windows draws the pointer on the image of the window, when it is over it; this turns it on or off, and
    // takes effect from the next frame.
    void cursor(bool ligado) {
        if (!sessao || !controla_cursor || ligado == cursor_ligado) return;
        try {
            sessao.IsCursorCaptureEnabled(ligado);
            cursor_ligado = ligado;
        } catch (winrt::hresult_error const&) {
            controla_cursor = false;
        }
    }

    bool iniciar(Placa& p, HWND w, bool conteudo, std::string& erro) {
        janela = w;
        so_conteudo = conteudo;
        if (!IsWindow(w)) {
            erro = tr("the window no longer exists");
            return false;
        }
        using winrt::Windows::Graphics::DirectX::DirectXPixelFormat;
        try {
            if (!wgc::GraphicsCaptureSession::IsSupported()) {
                erro = tr("this version of Windows does not capture windows through Windows.Graphics.Capture");
                return false;
            }
            ComPtr<IDXGIDevice> dxgi;
            winrt::check_hresult(p.dev.As(&dxgi));
            winrt::com_ptr<::IInspectable> insp;
            winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.Get(), insp.put()));
            c->d3d = insp.as<winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice>();
            auto fabrica = winrt::get_activation_factory<wgc::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
            winrt::check_hresult(fabrica->CreateForWindow(w, winrt::guid_of<wgc::GraphicsCaptureItem>(), winrt::put_abi(item)));
            c->tamanho = item.Size();
            pool = wgc::Direct3D11CaptureFramePool::CreateFreeThreaded(c->d3d, DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, c->tamanho);
            auto comum = c;
            tk_chegou = pool.FrameArrived([comum](wgc::Direct3D11CaptureFramePool const& fp, winrt::Windows::Foundation::IInspectable const&) {
                wgc::Direct3D11CaptureFrame f = fp.TryGetNextFrame();
                if (!f) return;
                const auto tam = f.ContentSize();
                std::lock_guard<std::mutex> g(comum->m);
                if (comum->ultimo) comum->ultimo.Close();
                comum->ultimo = f;
                if (tam.Width != comum->tamanho.Width || tam.Height != comum->tamanho.Height) {
                    comum->tamanho = tam;
                    fp.Recreate(comum->d3d, DirectXPixelFormat::B8G8R8A8UIntNormalized, 2, tam);
                }
            });
            tk_fechou = item.Closed([comum](wgc::GraphicsCaptureItem const&, winrt::Windows::Foundation::IInspectable const&) {
                comum->fechou = true;
            });
            sessao = pool.CreateCaptureSession(item);
            controla_cursor = winrt::Windows::Foundation::Metadata::ApiInformation::IsPropertyPresent(
                L"Windows.Graphics.Capture.GraphicsCaptureSession", L"IsCursorCaptureEnabled");
            sessao.StartCapture();
        } catch (winrt::hresult_error const& e) {
            // i18n: the Windows error code, and its description
            erro = formatar(tr("the window capture failed (%s: %s)"), hex_hr((HRESULT)e.code()).c_str(), utf8(std::wstring(e.message())).c_str());
            parar();
            return false;
        }
        return true;
    }

    void parar() {
        try {
            if (pool && tk_chegou.value) pool.FrameArrived(tk_chegou);
            if (item && tk_fechou.value) item.Closed(tk_fechou);
            if (sessao) sessao.Close();
            if (pool) pool.Close();
        } catch (...) {
        }
        tk_chegou = {};
        tk_fechou = {};
        sessao = nullptr;
        pool = nullptr;
        item = nullptr;
        std::lock_guard<std::mutex> g(c->m);
        if (c->ultimo) {
            c->ultimo.Close();
            c->ultimo = nullptr;
        }
    }

    // The box of the contents inside the image of the window, which is the window frame as the DWM draws it.
    bool caixa_do_conteudo(int larg, int alt, D3D11_BOX& b) {
        RECT moldura, conteudo;
        if (!area_da_janela(janela, false, moldura) || !area_da_janela(janela, true, conteudo)) return false;
        const LONG l = std::max(0L, conteudo.left - moldura.left), t = std::max(0L, conteudo.top - moldura.top);
        const LONG r = std::min((LONG)larg, conteudo.right - moldura.left), bt = std::min((LONG)alt, conteudo.bottom - moldura.top);
        if (r <= l || bt <= t) return false;
        b = {(UINT)l, (UINT)t, 0, (UINT)r, (UINT)bt, 1};
        return true;
    }

    // 1 new image in the frame; 0 nothing new; -1 the window closed.
    int pegar(Placa& p) {
        wgc::Direct3D11CaptureFrame f{nullptr};
        {
            std::lock_guard<std::mutex> g(c->m);
            f = c->ultimo;
            c->ultimo = nullptr;
        }
        if (!f) return c->fechou ? -1 : 0;
        int nova = 0;
        try {
            auto acesso = f.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            ComPtr<ID3D11Texture2D> t;
            winrt::check_hresult(acesso->GetInterface(IID_PPV_ARGS(&t)));
            const auto tam = f.ContentSize();
            D3D11_BOX b = {0, 0, 0, (UINT)tam.Width, (UINT)tam.Height, 1};
            if (so_conteudo) caixa_do_conteudo(tam.Width, tam.Height, b);
            if (p.compor(t.Get(), b)) nova = 1;
        } catch (winrt::hresult_error const&) {
        }
        f.Close();
        return nova;
    }
};

// The current source: a screen, a window, the test pattern or nothing (black).
struct Captura {
    Fonte f;
    std::unique_ptr<CapturaTela> tela;
    std::unique_ptr<CapturaJanela> janela;
    uint64_t k_padrao = 0;
    bool limpou = false;

    bool abrir(Placa& p, const Fonte& nova, std::string& erro) {
        tela.reset();
        janela.reset();
        f = nova;
        limpou = false;
        p.esquecer();
        if (f.tipo == Fonte::TELA) {
            tela = std::make_unique<CapturaTela>();
            if (!tela->iniciar(p, f.monitor, erro)) {
                tela.reset();
                f.tipo = Fonte::NENHUMA;
                return false;
            }
        } else if (f.tipo == Fonte::JANELA) {
            janela = std::make_unique<CapturaJanela>();
            if (!janela->iniciar(p, f.janela, f.so_conteudo, erro)) {
                janela.reset();
                f.tipo = Fonte::NENHUMA;
                return false;
            }
        }
        return true;
    }

    // 1 new image; 0 nothing new; -1 the source dropped (the screen comes back by itself; a closed window goes
    // black). With cursor, Windows draws the pointer on the image of the window.
    int pegar(Placa& p, int fps, bool cursor) {
        if (f.tipo == Fonte::PADRAO) {
            p.desenhar_padrao(k_padrao++, fps);
            return 1;
        }
        if (tela) return tela->pegar(p);
        if (janela) {
            janela->cursor(cursor);
            const int r = janela->pegar(p);
            if (r < 0 && !limpou) {
                p.esquecer();
                limpou = true;
            }
            return r;
        }
        return 0;
    }

    // The pointer to draw on the frame, only for a screen: on a window, Windows has already drawn it.
    const Cursor* cursor() const { return tela ? &tela->cursor : nullptr; }
    IDXGIOutput* saida_vblank() { return tela ? tela->saida.Get() : nullptr; }
    int hz() { return tela ? tela->hz : 0; }
};

// --- NVENC ----------------------------------------------------------------------------------

struct NvencEncoder : FrameEncoder {
    HMODULE dll = nullptr;
    NV_ENCODE_API_FUNCTION_LIST f = {};
    void* enc = nullptr;
    NV_ENC_REGISTERED_PTR registrado = nullptr;
    NV_ENC_OUTPUT_PTR saida = nullptr;

    ~NvencEncoder() override { fechar(); }

    std::string describe() const override { return ""; }

    void fechar() {
        if (enc) {
            if (saida) f.nvEncDestroyBitstreamBuffer(enc, saida);
            if (registrado) f.nvEncUnregisterResource(enc, registrado);
            f.nvEncDestroyEncoder(enc);
            enc = nullptr;
            saida = nullptr;
            registrado = nullptr;
        }
        if (dll) {
            FreeLibrary(dll);
            dll = nullptr;
        }
    }

    std::string falha(const char* onde, NVENCSTATUS st) {
        std::string m = formatar("%s (NVENC %d", onde, (int)st);
        if (enc && f.nvEncGetLastErrorString) {
            const char* t = f.nvEncGetLastErrorString(enc);
            if (t && *t) m += ": " + std::string(t);
        }
        return m + ")";
    }

    // The ultra-low latency settings, compatible with VisorSim's, and the H.264 VUI that the Python prototype
    // sent and the goggles displayed on 2026-12-07. PC Display on Tinkerglass asks for the color in BT.709, and
    // not in BT.601.
    bool start(ID3D11Device* dev, ID3D11Texture2D* entrada, int fps, double mbps, bool bt709, std::string& erro) override {
        dll = LoadLibraryW(L"nvEncodeAPI64.dll");
        if (!dll) {
            erro = tr("cannot find nvEncodeAPI64.dll, from the NVIDIA driver");
            return false;
        }
        auto versao_max = (NVENCSTATUS(NVENCAPI*)(uint32_t*))GetProcAddress(dll, "NvEncodeAPIGetMaxSupportedVersion");
        auto criar = (NVENCSTATUS(NVENCAPI*)(NV_ENCODE_API_FUNCTION_LIST*))GetProcAddress(dll, "NvEncodeAPICreateInstance");
        uint32_t vmax = 0;
        if (!versao_max || !criar || versao_max(&vmax) != NV_ENC_SUCCESS) {
            erro = tr("the entry functions are missing from nvEncodeAPI64.dll");
            return false;
        }
        if (((vmax >> 4) << 8 | (vmax & 0xf)) < (NVENCAPI_MAJOR_VERSION << 8 | NVENCAPI_MINOR_VERSION)) {
            erro = formatar(tr("the NVIDIA driver has NVENC API %u.%u, and VTX needs %d.%d: update the driver"),
                            vmax >> 4, vmax & 0xf, NVENCAPI_MAJOR_VERSION, NVENCAPI_MINOR_VERSION);
            return false;
        }
        f.version = NV_ENCODE_API_FUNCTION_LIST_VER;
        NVENCSTATUS st = criar(&f);
        if (st != NV_ENC_SUCCESS) {
            erro = falha("NvEncodeAPICreateInstance", st);
            return false;
        }
        NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS sessao = {};
        sessao.version = NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS_VER;
        sessao.deviceType = NV_ENC_DEVICE_TYPE_DIRECTX;
        sessao.device = dev;
        sessao.apiVersion = NVENCAPI_VERSION;
        st = f.nvEncOpenEncodeSessionEx(&sessao, &enc);
        if (st != NV_ENC_SUCCESS) {
            enc = nullptr;
            erro = falha(tr("the NVENC session did not open"), st);
            return false;
        }
        NV_ENC_PRESET_CONFIG preset = {};
        preset.version = NV_ENC_PRESET_CONFIG_VER;
        preset.presetCfg.version = NV_ENC_CONFIG_VER;
        st = f.nvEncGetEncodePresetConfigEx(enc, NV_ENC_CODEC_H264_GUID, NV_ENC_PRESET_P1_GUID,
                                            NV_ENC_TUNING_INFO_ULTRA_LOW_LATENCY, &preset);
        if (st != NV_ENC_SUCCESS) {
            erro = falha(tr("NVENC did not provide the ultra-low latency P1 preset"), st);
            return false;
        }
        NV_ENC_CONFIG cfg = preset.presetCfg;
        cfg.version = NV_ENC_CONFIG_VER;
        cfg.profileGUID = NV_ENC_H264_PROFILE_HIGH_GUID;
        cfg.gopLength = (uint32_t)fps;
        cfg.frameIntervalP = 1;  // no B-frames
        const uint32_t bits = (uint32_t)std::lround(mbps * 1e6);
        cfg.rcParams.rateControlMode = NV_ENC_PARAMS_RC_CBR;
        cfg.rcParams.multiPass = NV_ENC_MULTI_PASS_DISABLED;
        cfg.rcParams.averageBitRate = bits;
        cfg.rcParams.maxBitRate = bits;
        cfg.rcParams.vbvBufferSize = bits / (uint32_t)fps;  // one frame
        cfg.rcParams.vbvInitialDelay = bits / (uint32_t)fps;
        NV_ENC_CONFIG_H264& h = cfg.encodeCodecConfig.h264Config;
        h.idrPeriod = (uint32_t)fps;
        h.outputAUD = 1;
        h.repeatSPSPPS = 1;
        h.outputBufferingPeriodSEI = 0;
        h.outputPictureTimingSEI = 0;
        h.enableFillerDataInsertion = 0;
        h.maxNumRefFrames = 1;
        h.sliceMode = 3;  // one slice per frame
        h.sliceModeData = 1;
        NV_ENC_CONFIG_H264_VUI_PARAMETERS& vui = h.h264VUIParameters;
        vui.videoSignalTypePresentFlag = 1;
        vui.videoFormat = NV_ENC_VUI_VIDEO_FORMAT_UNSPECIFIED;
        vui.videoFullRangeFlag = 0;
        vui.colourDescriptionPresentFlag = 1;
        vui.colourPrimaries = NV_ENC_VUI_COLOR_PRIMARIES_UNSPECIFIED;
        vui.transferCharacteristics = NV_ENC_VUI_TRANSFER_CHARACTERISTIC_UNSPECIFIED;
        // NVENC converts the RGB with this matrix, and does not just write it down.
        vui.colourMatrix = bt709 ? NV_ENC_VUI_MATRIX_COEFFS_BT709 : NV_ENC_VUI_MATRIX_COEFFS_BT470BG;
        vui.bitstreamRestrictionFlag = 1;
        vui.timingInfoPresentFlag = 1;
        vui.numUnitInTicks = 1;
        vui.timeScale = 2u * (uint32_t)fps;

        NV_ENC_INITIALIZE_PARAMS ini = {};
        ini.version = NV_ENC_INITIALIZE_PARAMS_VER;
        ini.encodeGUID = NV_ENC_CODEC_H264_GUID;
        ini.presetGUID = NV_ENC_PRESET_P1_GUID;
        ini.tuningInfo = NV_ENC_TUNING_INFO_ULTRA_LOW_LATENCY;
        ini.encodeWidth = LARGURA;
        ini.encodeHeight = ALTURA;
        ini.darWidth = LARGURA;
        ini.darHeight = ALTURA;
        ini.maxEncodeWidth = LARGURA;
        ini.maxEncodeHeight = ALTURA;
        ini.frameRateNum = (uint32_t)fps;
        ini.frameRateDen = 1;
        ini.enablePTD = 1;
        ini.enableEncodeAsync = 0;
        ini.encodeConfig = &cfg;
        st = f.nvEncInitializeEncoder(enc, &ini);
        if (st != NV_ENC_SUCCESS) {
            erro = falha(tr("NVENC refused the configuration"), st);
            return false;
        }
        NV_ENC_CREATE_BITSTREAM_BUFFER bs = {};
        bs.version = NV_ENC_CREATE_BITSTREAM_BUFFER_VER;
        st = f.nvEncCreateBitstreamBuffer(enc, &bs);
        if (st != NV_ENC_SUCCESS) {
            erro = falha(tr("the NVENC output buffer was not created"), st);
            return false;
        }
        saida = bs.bitstreamBuffer;
        NV_ENC_REGISTER_RESOURCE reg = {};
        reg.version = NV_ENC_REGISTER_RESOURCE_VER;
        reg.resourceType = NV_ENC_INPUT_RESOURCE_TYPE_DIRECTX;
        reg.resourceToRegister = entrada;
        reg.width = LARGURA;
        reg.height = ALTURA;
        reg.bufferFormat = NV_ENC_BUFFER_FORMAT_ARGB;  // the byte order of DXGI's BGRA
        reg.bufferUsage = NV_ENC_INPUT_IMAGE;
        st = f.nvEncRegisterResource(enc, &reg);
        if (st != NV_ENC_SUCCESS) {
            erro = falha(tr("NVENC did not register the frame texture"), st);
            return false;
        }
        registrado = reg.registeredResource;
        return true;
    }

    bool encode(bool idr, std::vector<EncodedFrame>& ready, std::string& erro) override {
        ready.resize(1);  // NVENC always delivers the frame that it was given
        NV_ENC_MAP_INPUT_RESOURCE m = {};
        m.version = NV_ENC_MAP_INPUT_RESOURCE_VER;
        m.registeredResource = registrado;
        const double t0 = agora();
        NVENCSTATUS st = f.nvEncMapInputResource(enc, &m);
        const double t1 = agora();
        if (st != NV_ENC_SUCCESS) {
            erro = falha(tr("NVENC did not map the frame"), st);
            return false;
        }
        NV_ENC_PIC_PARAMS p = {};
        p.version = NV_ENC_PIC_PARAMS_VER;
        p.inputWidth = LARGURA;
        p.inputHeight = ALTURA;
        p.inputBuffer = m.mappedResource;
        p.bufferFmt = m.mappedBufferFmt;
        p.outputBitstream = saida;
        p.pictureStruct = NV_ENC_PIC_STRUCT_FRAME;
        p.frameIdx = (uint32_t)n;
        p.inputTimeStamp = n;
        if (idr) p.encodePicFlags = NV_ENC_PIC_FLAG_FORCEIDR | NV_ENC_PIC_FLAG_OUTPUT_SPSPPS;
        st = f.nvEncEncodePicture(enc, &p);
        const double t2 = agora();
        bool ok = st == NV_ENC_SUCCESS;
        if (!ok) erro = falha(tr("NVENC did not encode the frame"), st);
        if (ok) {
            NV_ENC_LOCK_BITSTREAM l = {};
            l.version = NV_ENC_LOCK_BITSTREAM_VER;
            l.outputBitstream = saida;
            st = f.nvEncLockBitstream(enc, &l);
            if (st == NV_ENC_SUCCESS) {
                const uint8_t* d = (const uint8_t*)l.bitstreamBufferPtr;
                ready[0].bytes.assign(d, d + l.bitstreamSizeInBytes);
                ready[0].idr = l.pictureType == NV_ENC_PIC_TYPE_IDR;
                f.nvEncUnlockBitstream(enc, saida);
            } else {
                ok = false;
                erro = falha(tr("NVENC did not deliver the frame"), st);
            }
        }
        f.nvEncUnmapInputResource(enc, m.mappedResource);
        ms_mapear = (t1 - t0) * 1e3;
        ms_codificar = (t2 - t1) * 1e3;
        ms_buscar = (agora() - t2) * 1e3;
        n++;
        return ok;
    }
};

// --- Graphics card power, through the NVIDIA driver profile --------------------------------
//
// With little for the card to do, the driver lowers the power state (P0 to P8), and NVENC, which encodes a
// frame in ~1.3 ms in P0/P2, starts to take from 4 to 20 ms during the switches, which become stutter on the
// goggles (measured on 2026-12-07). "Power management mode: Prefer maximum performance" in the NVIDIA control
// panel, in a profile only for goggles-utils.exe and goggles-utils-cli.exe, holds the high state while they
// run. The profile is written through NVAPI, called through the driver's nvapi_QueryInterface, with the
// structures checked against the size that nvapi.h gives.
//
// The structures, function IDs and constants in this namespace are adapted from nvapi.h, nvapi_interface.h
// and NvApiDriverSettings.h, from https://github.com/NVIDIA/nvapi
// SPDX-FileCopyrightText: Copyright (c) 2019-2026 NVIDIA CORPORATION & AFFILIATES. All rights reserved.
// SPDX-License-Identifier: MIT
// The full license text is in THIRD_PARTY_NOTICES.md.

namespace nvapi {
typedef int Status;
typedef uint16_t Texto[2048];
typedef void* Sessao;
typedef void* Perfil;

struct DadosPerfil {
    uint32_t versao;
    Texto nome;
    uint32_t placas, predefinido, aplicacoes, ajustes;
};
struct DadosAplicacao {
    uint32_t versao, predefinido;
    Texto nome, nome_amigavel, lancador, arquivo_na_pasta;
    uint32_t bits;
    Texto linha_de_comando;
};
#pragma pack(push, 4)
struct DadosAjuste {
    uint32_t versao;
    Texto nome;
    uint32_t id, tipo, origem, atual_predefinido, predefinido_valido;
    union {
        uint32_t u32;
        uint8_t bruto[4100];
    } predefinido, atual;
};
#pragma pack(pop)
static_assert(sizeof(DadosPerfil) == 4116, "NVDRS_PROFILE_V1");
static_assert(sizeof(DadosAplicacao) == 20492, "NVDRS_APPLICATION_V4");
static_assert(sizeof(DadosAjuste) == 12320 && offsetof(DadosAjuste, atual) == 8220, "NVDRS_SETTING_V1");
inline constexpr uint32_t VER_PERFIL = sizeof(DadosPerfil) | (1u << 16);
inline constexpr uint32_t VER_APLICACAO = sizeof(DadosAplicacao) | (4u << 16);
inline constexpr uint32_t VER_AJUSTE = sizeof(DadosAjuste) | (1u << 16);
inline constexpr uint32_t PREFERRED_PSTATE_ID = 0x1057EB71;
inline constexpr uint32_t PREFER_MAX = 1;
inline constexpr Status OK = 0, PERFIL_NAO_EXISTE = -163, AJUSTE_NAO_EXISTE = -160, EXECUTAVEL_NAO_EXISTE = -166;
inline const wchar_t* NOME_PERFIL = L"Goggles Utils";
inline const wchar_t* EXECUTAVEIS[] = {L"goggles-utils.exe", L"goggles-utils-cli.exe"};

struct Api {
    HMODULE dll = nullptr;
    Sessao s = nullptr;
    Status (*inicializar)() = nullptr;
    Status (*criar_sessao)(Sessao*) = nullptr;
    Status (*destruir_sessao)(Sessao) = nullptr;
    Status (*carregar)(Sessao) = nullptr;
    Status (*salvar)(Sessao) = nullptr;
    Status (*achar_perfil)(Sessao, const uint16_t*, Perfil*) = nullptr;
    Status (*criar_perfil)(Sessao, DadosPerfil*, Perfil*) = nullptr;
    Status (*apagar_perfil)(Sessao, Perfil) = nullptr;
    Status (*criar_aplicacao)(Sessao, Perfil, DadosAplicacao*) = nullptr;
    Status (*achar_aplicacao)(Sessao, const uint16_t*, Perfil*, DadosAplicacao*) = nullptr;
    Status (*gravar_ajuste)(Sessao, Perfil, DadosAjuste*) = nullptr;
    Status (*ler_ajuste)(Sessao, Perfil, uint32_t, DadosAjuste*) = nullptr;

    ~Api() {
        if (s) destruir_sessao(s);
        if (dll) FreeLibrary(dll);
    }

    bool abrir(std::string& erro) {
        dll = LoadLibraryW(L"nvapi64.dll");
        auto qi = dll ? (void* (*)(uint32_t))GetProcAddress(dll, "nvapi_QueryInterface") : nullptr;
        if (!qi) {
            erro = tr("cannot find nvapi64.dll, from the NVIDIA driver");
            return false;
        }
        inicializar = (decltype(inicializar))qi(0x0150e828);
        criar_sessao = (decltype(criar_sessao))qi(0x0694d52e);
        destruir_sessao = (decltype(destruir_sessao))qi(0xdad9cff8);
        carregar = (decltype(carregar))qi(0x375dbd6b);
        salvar = (decltype(salvar))qi(0xfcbc7e14);
        achar_perfil = (decltype(achar_perfil))qi(0x7e4a9a0b);
        criar_perfil = (decltype(criar_perfil))qi(0xcc176068);
        apagar_perfil = (decltype(apagar_perfil))qi(0x17093206);
        criar_aplicacao = (decltype(criar_aplicacao))qi(0x4347a9de);
        achar_aplicacao = (decltype(achar_aplicacao))qi(0xeee566b2);
        gravar_ajuste = (decltype(gravar_ajuste))qi(0x577dd202);
        ler_ajuste = (decltype(ler_ajuste))qi(0x73bf8338);
        if (!inicializar || !criar_sessao || !destruir_sessao || !carregar || !salvar || !achar_perfil || !criar_perfil ||
            !apagar_perfil || !criar_aplicacao || !achar_aplicacao || !gravar_ajuste || !ler_ajuste) {
            erro = tr("the profile functions are missing from the driver's NVAPI");
            return false;
        }
        Status st = inicializar();
        if (st == OK) st = criar_sessao(&s);
        if (st == OK) st = carregar(s);
        if (st != OK) {
            erro = formatar(tr("NVAPI did not open the driver profiles (%d)"), st);
            return false;
        }
        return true;
    }
};

inline void copiar(Texto& t, const wchar_t* s) {
    memset(t, 0, sizeof t);
    for (size_t i = 0; s[i] && i < 2047; i++) t[i] = (uint16_t)s[i];
}

// The power mode value in effect for the executable: -1 without a profile or without the setting in it.
inline int64_t energia_de(Api& a, const wchar_t* exe) {
    Texto nome;
    copiar(nome, exe);
    Perfil p = nullptr;
    auto app = std::make_unique<DadosAplicacao>();
    memset(app.get(), 0, sizeof *app);
    app->versao = VER_APLICACAO;
    if (a.achar_aplicacao(a.s, nome, &p, app.get()) != OK) return -1;
    auto aj = std::make_unique<DadosAjuste>();
    memset(aj.get(), 0, sizeof *aj);
    aj->versao = VER_AJUSTE;
    if (a.ler_ajuste(a.s, p, PREFERRED_PSTATE_ID, aj.get()) != OK) return -1;
    return aj->atual.u32;
}
}  // namespace nvapi

// The power mode of goggles-utils.exe: -2 without NVAPI, -1 without a profile, or the driver's value.
inline int64_t energia_atual(const wchar_t* exe = nvapi::EXECUTAVEIS[0]) {
    nvapi::Api a;
    std::string e;
    if (!a.abrir(e)) return -2;
    return nvapi::energia_de(a, exe);
}

inline const char* nome_energia(int64_t v) {
    switch (v) {
        case -2: return tr("no NVIDIA driver");  // i18n: goes after "graphics card power: "
        case -1: return tr("no Goggles Utils profile: the driver default, which lowers the power when the card is not busy");
        case 0: return tr("adaptive");  // i18n: a power mode, after "graphics card power: "
        case 1: return tr("maximum performance");
        case 2: return tr("controlled by the driver");  // i18n: a power mode, after "graphics card power: "
        case 3: return tr("consistent performance");
        case 4: return tr("minimum power");  // i18n: a power mode, after "graphics card power: "
        case 5: return tr("optimal power");
        default: return tr("unknown value");
    }
}

// Writes (ligar) or deletes the Goggles Utils profile in the driver. Returns empty if it worked, or the error.
inline std::string energia_gravar(bool ligar) {
    nvapi::Api a;
    std::string erro;
    if (!a.abrir(erro)) return erro;
    nvapi::Texto nome;
    nvapi::copiar(nome, nvapi::NOME_PERFIL);
    nvapi::Perfil p = nullptr;
    nvapi::Status st = a.achar_perfil(a.s, nome, &p);
    if (!ligar) {
        if (st == nvapi::PERFIL_NAO_EXISTE) return "";
        if (st == nvapi::OK) st = a.apagar_perfil(a.s, p);
        if (st == nvapi::OK) st = a.salvar(a.s);
        return st == nvapi::OK ? "" : formatar(tr("the Goggles Utils profile was not removed from the driver (NVAPI %d)"), st);
    }
    if (st == nvapi::PERFIL_NAO_EXISTE) {
        auto dp = std::make_unique<nvapi::DadosPerfil>();
        memset(dp.get(), 0, sizeof *dp);
        dp->versao = nvapi::VER_PERFIL;
        nvapi::copiar(dp->nome, nvapi::NOME_PERFIL);
        st = a.criar_perfil(a.s, dp.get(), &p);
    }
    // Each executable goes into the profile; if one is already in another profile, the setting goes there too.
    std::vector<nvapi::Perfil> perfis = {p};
    auto app = std::make_unique<nvapi::DadosAplicacao>();
    for (const wchar_t* exe : nvapi::EXECUTAVEIS) {
        if (st != nvapi::OK) break;
        nvapi::copiar(nome, exe);
        nvapi::Perfil q = nullptr;
        memset(app.get(), 0, sizeof *app);
        app->versao = nvapi::VER_APLICACAO;
        st = a.achar_aplicacao(a.s, nome, &q, app.get());
        if (st == nvapi::EXECUTAVEL_NAO_EXISTE) {
            memset(app.get(), 0, sizeof *app);
            app->versao = nvapi::VER_APLICACAO;
            nvapi::copiar(app->nome, exe);
            nvapi::copiar(app->nome_amigavel, nvapi::NOME_PERFIL);
            st = a.criar_aplicacao(a.s, p, app.get());
        } else if (st == nvapi::OK && q != p) {
            perfis.push_back(q);
        }
    }
    auto aj = std::make_unique<nvapi::DadosAjuste>();
    for (nvapi::Perfil q : perfis) {
        if (st != nvapi::OK) break;
        memset(aj.get(), 0, sizeof *aj);
        aj->versao = nvapi::VER_AJUSTE;
        aj->id = nvapi::PREFERRED_PSTATE_ID;
        aj->tipo = 0;  // NVDRS_DWORD_TYPE
        aj->atual.u32 = nvapi::PREFER_MAX;
        st = a.gravar_ajuste(a.s, q, aj.get());
    }
    if (st == nvapi::OK) st = a.salvar(a.s);
    return st == nvapi::OK ? "" : formatar(tr("the profile was not saved to the driver (NVAPI %d)"), st);
}

// --- The rates ------------------------------------------------------------------------------
// The frames per second and the video bitrate that the app offers, and the recommended pair between them. The
// lowest recommended bitrate is 0.24 Mb per frame, rounded up to the next one in the list: 24 Mb/s at 100
// frames/s and 16 at 60, the same as VisorSim's.

inline constexpr int QUADROS_OPCOES[] = {50, 60, 100, 120};
inline constexpr int TAXAS_OPCOES[] = {10, 12, 16, 20, 24, 30, 32, 40, 50};

// The frame rates that go with the goggles: the ones offered, in ascending order, and the best one, which is the
// default and as far as a bitrate pulls them.
struct FrameRates {
    const int *first, *last;
    int best;
    const int* begin() const { return first; }
    const int* end() const { return last; }
    size_t size() const { return size_t(last - first); }
};

// The rate at which the screen of the Goggles 3 scans has not been measured: the 120 is chosen by hand.
inline constexpr FrameRates GOGGLES_3_RATES = {std::begin(QUADROS_OPCOES), std::end(QUADROS_OPCOES), 100};

// The screen of the Goggles N3 is a 60 Hz one, by DJI's specification, and 50 and 100 do not divide evenly into it.
// The 120 is for the delay, because each image is newer when the screen takes it. On real goggles, it was better to
// fly a simulator with, and PC Sim counted all 120 as handed to the screen, with no Drops.
inline constexpr int N3_OPTIONS[] = {60, 120};
inline constexpr FrameRates GOGGLES_N3_RATES = {std::begin(N3_OPTIONS), std::end(N3_OPTIONS), 120};

// The lowest bitrate in the list that gives 0.24 Mb per frame: 12 at 50, 16 at 60, 24 at 100, 30 at 120.
inline int taxa_indicada(int fps) {
    for (int m : TAXAS_OPCOES)
        if (m * 100 >= fps * 24) return m;
    return TAXAS_OPCOES[std::size(TAXAS_OPCOES) - 1];
}

// The highest frame rate, up to the best one, whose recommended bitrate this one reaches; below all of them, the lowest.
inline int quadros_indicados(int mbps, const FrameRates& rates = GOGGLES_3_RATES) {
    int melhor = *rates.begin();
    for (int f : rates)
        if (f <= rates.best && taxa_indicada(f) <= mbps) melhor = f;
    return melhor;
}

// The pair that the app shows, and which of the two the person chose last, the one that drives the other. Changing the
// frame rate sets the bitrate to the one recommended for it; choosing the bitrate sets the frame rate to the
// best for it. After that, touching the one that was adjusted is fine tuning and does not adjust the other
// back: lowering the bitrate below the recommended one keeps the frame rate, and changing the frame rate keeps
// the bitrate that the person chose, if it is enough; if it is not, it goes up to the recommended one. The
// bitrate never takes away the 120 that the person chose, as long as it is high enough for it.
struct Par {
    enum Guia { QUADROS, TAXA };
    int fps = 100, mbps = 24;
    Guia guia = QUADROS;
    FrameRates rates = GOGGLES_3_RATES;

    // On opening, with the saved pair: a bitrate above the recommended one was the person's choice.
    static Par de(int fps, int mbps, const FrameRates& rates = GOGGLES_3_RATES) {
        return {fps, mbps, mbps > taxa_indicada(fps) ? TAXA : QUADROS, rates};
    }

    Par com_quadros(int f) const {
        if (guia == TAXA && mbps >= taxa_indicada(f)) return {f, mbps, TAXA, rates};
        return {f, taxa_indicada(f), QUADROS, rates};
    }

    Par com_taxa(int m) const {
        if (guia == QUADROS && m < taxa_indicada(fps)) return {fps, m, QUADROS, rates};
        int f = quadros_indicados(m, rates);
        if (fps > f && taxa_indicada(fps) <= m) f = fps;
        return {f, m, TAXA, rates};
    }
};

// --- The sending ----------------------------------------------------------------------------

// Where the video goes. Without host, the real goggles; with it, a test receiver.
struct Destino {
    enum Tipo { TINKERGLASS, TINKERGLASS_N3, VISOR };  // the first two are Goggles 3 and Goggles N3, and Visor is on Goggles 3
    static constexpr const char* IDS[] = {"tinkerglass", "tinkerglass-n3", "visor"};
    Tipo tipo = TINKERGLASS;
    std::string host;
    int porta = 0;

    // The name in --target and in the settings.
    const char* id() const { return IDS[tipo]; }

    const char* nome() const {
        switch (tipo) {
            case VISOR: return tr("Visor PC Sim");  // i18n: goes inside a sentence, as in "transmitting to %s"; without an article
            case TINKERGLASS_N3: return tr("Tinkerglass PC Sim");  // i18n: goes inside a sentence, as in "transmitting to %s"; without an article
            default: return tr("Tinkerglass PC Display");  // i18n: goes inside a sentence, as in "transmitting to %s"; without an article
        }
    }

    // Whether the video goes over the goggles USB network, which has to be set up.
    bool over_network() const { return tipo != TINKERGLASS; }

    const FrameRates& frame_rates() const { return tipo == TINKERGLASS_N3 ? GOGGLES_N3_RATES : GOGGLES_3_RATES; }

    std::unique_ptr<Saida> abrir(bool diagnostico) const {
        if (!over_network()) return std::make_unique<tinkerglass::PcDisplay>(host, porta);
        const char* refused = tipo == VISOR ? N_("the goggles refused the connection: open More > PC Sim on them")
                                            : N_("the goggles refused the connection: open Mods > PC Sim N3 > Open on them");
        return std::make_unique<Visor>(host.empty() ? OCULOS : host, porta ? porta : PORTA_PCSIM, diagnostico, refused);
    }

    // One of the IDS, followed by @H:P for a test receiver.
    bool ler(const std::string& s) {
        const int qual = ler_ponta(s, {IDS[TINKERGLASS], IDS[TINKERGLASS_N3], IDS[VISOR]}, host, porta);
        if (qual >= 0) tipo = (Tipo)qual;
        return qual >= 0;
    }
};

// Which encoder makes the H.264. AUTO is NVENC on an NVIDIA card, and the one that the driver offers through Windows on
// the others, or if NVENC does not open.
enum class EncoderChoice { AUTO, NVENC, WINDOWS };

// The value of --encoder. false if there is no such encoder.
inline bool read_encoder(const std::string& s, EncoderChoice& e) {
    if (s != "nvidia" && s != "windows") return false;
    e = s == "nvidia" ? EncoderChoice::NVENC : EncoderChoice::WINDOWS;
    return true;
}

inline constexpr UINT NVIDIA_VENDOR = 0x10DE;

// Whether graphics card 0, the only one that VTX uses, is an NVIDIA card. Without one that answers, true: the error is
// then the one about the card.
inline bool card_is_nvidia(IDXGIAdapter1* card = nullptr) {
    ComPtr<IDXGIFactory1> f;
    ComPtr<IDXGIAdapter1> first = card;
    DXGI_ADAPTER_DESC1 d = {};
    if (!first && (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) || FAILED(f->EnumAdapters1(0, &first)))) return true;
    return FAILED(first->GetDesc1(&d)) || d.VendorId == NVIDIA_VENDOR;
}

struct Ajustes {
    int fps = 100;
    double mbps = 24;  // the one recommended for 100
    Destino destino;
    EncoderChoice encoder = EncoderChoice::AUTO;
    double segundos = 0;           // 0: until asked to stop
    std::string relogio = "auto";  // auto, vblank or timer
    std::string arquivo;           // writes the H.264 that was sent
    std::string registro;          // writes the times of each frame as CSV
    bool diagnostico = true;
    double periodo_medidas = 5;    // s between two Medidas
};

enum class Evento { INFO, PROCURANDO, CONECTADO, CAIU, FONTE, IMAGEM, AVISO, ERRO };

struct Medidas {  // of each periodo_medidas
    double t = 0;  // s since the start
    uint64_t total = 0;
    double fps = 0, mbps = 0, imagens = 0, tique_max_ms = 0, cod_med_ms = 0, cod_max_ms = 0;
    uint64_t longos = 0, pulados = 0, estouros = 0;
    bool fonte_caida = false;
    std::string oculos;               // what the goggles say about what they received
    std::vector<std::string> linhas;  // the first raw lines from the goggles
};

// The stats that go to the corner of the goggles, short and in whole numbers, one below the other: "100 fps",
// and below it "24 Mbps".
inline std::string texto_medidas(double fps, double mbps) { return formatar("%.0f fps\n%.0f Mbps", fps, mbps); }

// The color as RRGGBB in hexadecimal, with or without the # in front.
inline bool ler_cor(const std::string& texto, uint32_t& cor) {
    const std::string s = !texto.empty() && texto[0] == '#' ? texto.substr(1) : texto;
    if (s.size() != 6 || !std::all_of(s.begin(), s.end(), [](char c) { return isxdigit((unsigned char)c) != 0; })) return false;
    cor = (uint32_t)std::stoul(s, nullptr, 16);
    return true;
}

// Where to say how the experimental encoder went.
inline const char* ISSUES = "github.com/vsserafim/goggles-utils/issues";

// i18n: a single line, best under 105 characters; %s is the address of a web page
inline std::string experimental_notice() { return formatar(tr("VTX on this graphics card is experimental: tell us how it goes at %s"), ISSUES); }

struct Envio {
    Ajustes o;
    std::atomic<bool> parar{false};
    std::atomic<bool> experimental{false};  // whether it uses the experimental encoder, or tried to
    // The mouse pointer and the stats on the goggles, with their size and color; they take effect from the next
    // tick, also with the sending running.
    std::atomic<bool> mostrar_cursor{true}, mostrar_medidas{false};
    std::atomic<int> tamanho_medidas{TAMANHO_MEDIDAS_PADRAO};
    std::atomic<uint32_t> cor_medidas{COR_MEDIDAS_PADRAO};
    std::function<void(Evento, const std::string&)> avisar = [](Evento, const std::string&) {};
    std::function<void(const Medidas&)> medir = [](const Medidas&) {};

    // Switches the source without dropping the connection; takes effect on the next tick.
    void trocar(const Fonte& f) {
        std::lock_guard<std::mutex> g(mf);
        proxima = f;
        tem_proxima = true;
    }

    int rodar(const Fonte& inicial) {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        DWORD prioridade = GetPriorityClass(GetCurrentProcess());
        timeBeginPeriod(1);
        SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);
        DWORD tarefa = 0;
        HANDLE mmcss = AvSetMmThreadCharacteristicsW(L"Capture", &tarefa);
        const int prioridade_thread = GetThreadPriority(GetCurrentThread());
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
        int codigo = 1;
        try {
            codigo = laco(inicial);
        } catch (winrt::hresult_error const& e) {
            avisar(Evento::ERRO, formatar(tr("Windows error: %s"), utf8(std::wstring(e.message())).c_str()));
        } catch (std::exception const& e) {
            avisar(Evento::ERRO, formatar(tr("error: %s"), e.what()));
        }
        SetThreadPriority(GetCurrentThread(), prioridade_thread);
        if (mmcss) AvRevertMmThreadCharacteristics(mmcss);
        SetPriorityClass(GetCurrentProcess(), prioridade);
        timeEndPeriod(1);
        if (SUCCEEDED(com)) CoUninitialize();
        return codigo;
    }

private:
    std::mutex mf;
    Fonte proxima;
    bool tem_proxima = false;

    std::unique_ptr<FrameEncoder> open_encoder(Placa& p, bool bt709, std::string& error) {
        auto start = [&](std::unique_ptr<FrameEncoder> e, std::string& why) {
            if (!e->start(p.dev.Get(), p.quadro_final.Get(), o.fps, o.mbps, bt709, why)) e.reset();
            return e;
        };
        const bool nvenc = o.encoder == EncoderChoice::NVENC || (o.encoder == EncoderChoice::AUTO && card_is_nvidia(p.adaptador.Get()));
        if (nvenc) {
            auto e = start(std::make_unique<NvencEncoder>(), error);
            if (e || o.encoder == EncoderChoice::NVENC) return e;
            avisar(Evento::INFO, formatar(tr("%s; trying the encoder that the driver offers through Windows"), error.c_str()));  // i18n: %s is why NVENC did not open
        }
        std::string why;
        auto e = start(std::make_unique<media_foundation::Encoder>(), why);
        experimental = e || !nvenc;  // also if it did not open, which is when a report helps the most
        if (experimental) avisar(Evento::INFO, experimental_notice());
        // With both refused on an NVIDIA card, the reason that helps is NVENC's, such as an old driver.
        if (!e) error = nvenc ? formatar("%s; %s", error.c_str(), why.c_str()) : why;
        return e;
    }

    int laco(const Fonte& inicial) {
        std::string erro;
        {
            const int64_t v = energia_atual();
            if (v != -2)
                avisar(Evento::INFO,
                       formatar(v == nvapi::PREFER_MAX ? tr("graphics card power: %s")  // i18n: "maximum performance", "adaptive"…
                                : tr("graphics card power: %s; NVENC varies with it, and the Goggles Utils profile holds it steady"),
                                nome_energia(v)));
        }
        Placa placa;
        if (!placa.iniciar(erro)) {
            avisar(Evento::ERRO, erro);
            return 1;
        }
        const std::unique_ptr<Saida> oculos = o.destino.abrir(o.diagnostico);
        const std::unique_ptr<FrameEncoder> cod = open_encoder(placa, oculos->bt709(), erro);
        if (!cod) {
            avisar(Evento::ERRO, erro);
            return 1;
        }
        if (const std::string which = cod->describe(); !which.empty()) avisar(Evento::INFO, which);
        Captura cap;
        if (!cap.abrir(placa, inicial, erro)) {
            avisar(Evento::ERRO, erro);
            return 1;
        }
        avisar(Evento::FONTE, descrever_fonte(inicial));

        Temporizador tempo;
        int divisor = 0;
        auto escolher_relogio = [&] {
            divisor = 0;
            if (o.relogio != "timer" && cap.saida_vblank()) divisor = divisor_vblank(cap.hz(), o.fps);
            if (divisor) {
                // i18n: the clock sets the pace of the frames; here, one goes at every N vblanks of the screen
                avisar(Evento::INFO, formatar(tr("clock: the screen vblank, one frame every %d"), divisor));
            } else {
                avisar(Evento::INFO,
                       formatar(cap.hz() > 0  // i18n: the refresh rate of the screen is not a multiple of the frames per second
                                    ? tr("clock: high-resolution timer, one frame every %.2f ms (the screen rate is not a multiple: its image may judder)")
                                    : tr("clock: high-resolution timer, one frame every %.2f ms"),
                                1000.0 / o.fps));
                tempo.iniciar(o.fps);
            }
        };
        escolher_relogio();

        FILE* arq = nullptr;
        if (!o.arquivo.empty() && fopen_s(&arq, o.arquivo.c_str(), "wb") != 0) {
            avisar(Evento::ERRO, formatar(tr("could not open the file %s"), o.arquivo.c_str()));
            return 1;
        }
        FILE* reg = nullptr;
        if (!o.registro.empty()) {
            if (fopen_s(&reg, o.registro.c_str(), "w") != 0) {
                avisar(Evento::ERRO, formatar(tr("could not open the file %s"), o.registro.c_str()));
                if (arq) fclose(arq);
                return 1;
            }
            fprintf(reg, "frame,tick_s,delay_ms,capture_ms,encode_ms,send_ms,bytes,new_image,skipped,prepare_ms,encoder_ms,fetch_ms\n");
        }

        bool conectado = false;
        const double inicio = agora();
        uint64_t total_quadros = 0, total_bytes = 0;
        std::string ultimo_aviso;
        bool fonte_caida = false;
        int codigo = 0;
        auto acabou = [&] { return parar || (o.segundos > 0 && agora() - inicio >= o.segundos); };

        while (!acabou()) {
            // Connects, and reconnects when the goggles close the receiver or leave USB.
            if (!conectado || oculos->caiu) {
                if (conectado) {
                    const std::string motivo = oculos->motivo();
                    if (oculos->encerrada()) {
                        avisar(Evento::ERRO, formatar(tr("the transmission stopped: %s"), motivo.c_str()));
                        break;
                    }
                    // i18n: why the connection dropped
                    avisar(Evento::CAIU, formatar(tr("%s; trying again every second"),
                                                  motivo.empty() ? tr("the connection dropped") : motivo.c_str()));
                }
                conectado = false;
                oculos->fechar();
                const Resultado r = oculos->conectar(o.fps, acabou, erro);
                if (r != CONECTADA && parar) break;
                if (r == DESISTIR) {
                    avisar(Evento::ERRO, erro);
                    codigo = 1;
                    break;
                }
                if (r == TENTAR_DE_NOVO) {
                    if (erro != ultimo_aviso) avisar(Evento::PROCURANDO, erro);
                    ultimo_aviso = erro;
                    for (int i = 0; i < 10 && !acabou(); i++) Sleep(100);
                    continue;
                }
                ultimo_aviso.clear();
                conectado = true;
                // i18n: "connected to PC Display on Tinkerglass 0.5.0, over USB" or the like
                avisar(Evento::CONECTADO, formatar(tr("%s; %d fps, %g Mb/s"), oculos->descrever().c_str(), o.fps, o.mbps));
                if (!divisor) tempo.iniciar(o.fps);
            }

            Medidas m;
            std::wstring medidas_oculos;  // as of the last measurement, in the corner of the goggles; before it, nothing
            const std::wstring nada;
            double j_ini = agora(), ultimo_envio = 0, cod_soma = 0, envio_max = 0;
            uint64_t j_quadros = 0, j_bytes = 0, j_imagens = 0;
            bool idr = true;
            int vblanks = 0;
            std::vector<EncodedFrame> prontos;  // what came out of the encoder on the previous tick, which goes out at the start of this one
            while (!acabou() && !oculos->caiu) {
                int64_t pulados = 0;
                double atraso = 0;
                if (divisor) {
                    IDXGIOutput* s = cap.saida_vblank();
                    do {
                        s->WaitForVBlank();
                    } while (++vblanks % divisor);
                } else {
                    atraso = tempo.esperar(pulados);
                }
                // The frame encoded on the previous tick goes out first: this way the sending lands on the
                // tick, and the NVENC time, which goes from 1.5 to 10 ms depending on the clocks of the card,
                // does not reach the goggles. It costs one period of latency.
                const double t_tique = agora();
                double t_env = t_tique;
                if (!prontos.empty()) {
                    for (const EncodedFrame& f : prontos) {
                        if (!oculos->mandar(f.bytes.data(), (uint32_t)f.bytes.size(), f.idr)) break;
                        if (arq) fwrite(f.bytes.data(), 1, f.bytes.size(), arq);
                        j_quadros++;
                        j_bytes += f.bytes.size();
                        total_quadros++;
                        total_bytes += f.bytes.size();
                    }
                    if (oculos->caiu) break;
                    if (oculos->quer_inteiro()) idr = true;
                    t_env = agora();
                    envio_max = std::max(envio_max, t_env - t_tique);
                    if (ultimo_envio > 0) {
                        m.tique_max_ms = std::max(m.tique_max_ms, (t_tique - ultimo_envio) * 1e3);
                        if (t_tique - ultimo_envio > 1.5 / o.fps) m.longos++;
                    }
                    ultimo_envio = t_tique;
                }

                // The source that the interface switched to, without dropping the connection.
                {
                    Fonte nova;
                    bool trocar_agora = false;
                    {
                        std::lock_guard<std::mutex> g(mf);
                        if (tem_proxima) {
                            nova = proxima;
                            tem_proxima = false;
                            trocar_agora = true;
                        }
                    }
                    if (trocar_agora) {
                        if (cap.abrir(placa, nova, erro)) {
                            avisar(Evento::FONTE, descrever_fonte(nova));
                        } else {
                            // i18n: what went wrong; the goggles get a black image
                            avisar(Evento::AVISO, formatar(tr("%s; sending black"), erro.c_str()));
                        }
                        fonte_caida = false;
                        idr = true;
                        const int antes = divisor;
                        escolher_relogio();
                        if (antes && !divisor) tempo.iniciar(o.fps);
                        vblanks = 0;
                    }
                }

                const uint64_t imagens_antes = j_imagens;
                const bool com_cursor = mostrar_cursor;
                const int r = cap.pegar(placa, o.fps, com_cursor);
                if (r > 0) j_imagens++;
                if (r < 0) {
                    m.fonte_caida = true;
                    if (!fonte_caida)
                        avisar(Evento::AVISO, cap.f.tipo == Fonte::JANELA ? tr("the window closed; sending black until you choose another source")
                                                                          : tr("the screen duplication dropped; holding the last image until it is back"));
                    fonte_caida = true;
                } else if (fonte_caida && cap.f.tipo == Fonte::TELA) {
                    avisar(Evento::INFO, tr("the screen duplication is back"));
                    fonte_caida = false;
                }
                placa.finalizar(com_cursor ? cap.cursor() : nullptr, mostrar_medidas ? medidas_oculos : nada,
                                {tamanho_medidas, cor_medidas});
                if (!placa.erro.empty()) {
                    avisar(Evento::AVISO, placa.erro);
                    placa.erro.clear();
                }
                if (placa.geometria_nova) {
                    placa.geometria_nova = false;
                    avisar(Evento::IMAGEM, descrever_encaixe(placa.largura, placa.altura));
                }
                const double t_cap = agora();
                if (!cod->encode(idr, prontos, erro)) {
                    avisar(Evento::ERRO, erro);
                    codigo = 1;
                    parar = true;
                    break;
                }
                idr = false;
                const double t_cod = agora();
                size_t bytes = 0;
                for (const EncodedFrame& f : prontos) bytes += f.bytes.size();
                if (reg)
                    fprintf(reg, "%llu,%.6f,%.3f,%.3f,%.3f,%.3f,%zu,%d,%lld,%.3f,%.3f,%.3f\n", (unsigned long long)cod->n - 1,
                            t_tique - inicio, atraso * 1e3, (t_cap - t_env) * 1e3, (t_cod - t_cap) * 1e3, (t_env - t_tique) * 1e3,
                            bytes, (int)(j_imagens != imagens_antes), (long long)pulados, cod->ms_mapear, cod->ms_codificar,
                            cod->ms_buscar);
                m.pulados += (uint64_t)pulados;
                cod_soma += t_cod - t_cap;
                m.cod_max_ms = std::max(m.cod_max_ms, (t_cod - t_cap) * 1e3);
                if (t_cod - t_tique > 1.0 / o.fps) m.estouros++;

                const double dt = t_cod - j_ini;
                if (dt >= o.periodo_medidas) {
                    m.t = t_cod - inicio;
                    m.total = total_quadros;
                    m.fps = j_quadros / dt;
                    m.mbps = j_bytes * 8e-6 / dt;
                    m.imagens = cap.f.tipo == Fonte::PADRAO ? 0 : j_imagens / dt;
                    m.cod_med_ms = cod_soma / std::max<uint64_t>(j_quadros, 1) * 1e3;
                    oculos->diagnosticar(m.oculos, m.linhas);
                    medir(m);
                    medidas_oculos = larga(texto_medidas(m.fps, m.mbps));
                    m = Medidas();
                    j_ini = agora();
                    j_quadros = j_bytes = j_imagens = 0;
                    cod_soma = 0;
                }
            }
        }

        if (arq) fclose(arq);
        if (reg) fclose(reg);
        const std::string resumo = oculos->resumo();
        // i18n: at the end, "the goggles showed 100 frames…" or the like
        avisar(Evento::INFO, formatar(tr_n("end: %llu frame, %.1f MB; %s", "end: %llu frames, %.1f MB; %s", total_quadros),
                                      (unsigned long long)total_quadros, total_bytes / 1e6, resumo.c_str()));
        oculos->fechar();
        return codigo;
    }
};
