// video_view.h: the LiveView surface, on Direct2D. Shows the last picture received, in its own aspect
// ratio, with black around it, or a text when there is nothing to show.
//
// Draws on its own thread: whoever decodes only swaps the picture, and the window, busy with a list or a
// menu, does not make the video stutter. If the screen cannot keep up, the pictures in between are lost, not delayed.

#pragma once

#include "language.h"

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

class TelaVideo {
public:
    struct Passo {
        std::wstring titulo, texto;
    };
    // What is read when there is no picture: a title, a text and, if any, numbered steps.
    struct Aviso {
        std::wstring titulo, texto;
        std::vector<Passo> passos;

        std::wstring corrido() const {  // in a single text, for the screen reader
            std::wstring t = titulo + L". " + texto;
            for (size_t i = 0; i < passos.size(); i++)
                t += L"\n" + std::to_wstring(i + 1) + L". " + passos[i].titulo + L". " + passos[i].texto;
            return t;
        }
    };
    struct Paleta {
        COLORREF fundo, texto, suave, destaque;
    };

    ~TelaVideo() { fechar(); }

    void abrir(HWND h, int largura, int altura) {
        janela_ = h;
        l_ = largura;
        a_ = altura;
        thread_ = std::thread([this] { desenhar(); });
    }

    void fechar() {
        {
            std::lock_guard<std::mutex> g(m_);
            fechar_ = true;
        }
        cv_.notify_one();
        if (thread_.joinable()) thread_.join();
    }

    // From any thread. Swaps the vector for that of a picture already shown, so as not to allocate 8 MB per picture.
    void imagem(std::vector<uint8_t>& b) {
        {
            std::lock_guard<std::mutex> g(m_);
            nova_.swap(b);
            tem_nova_ = true;
        }
        cv_.notify_one();
    }

    // Without a picture, only the notice; with one, the notice goes on top, with the picture darkened.
    void avisar(const Aviso& a) { mudar([&] { aviso_ = a; }); }
    void sem_aviso() { mudar([&] { aviso_ = {}; }); }
    void sem_imagem() {
        mudar([&] {
            limpar_ = true;
            tem_nova_ = false;
        });
    }
    void proporcao(double p) { mudar([&] { proporcao_ = p; }); }  // that of the goggles picture, which ffmpeg stretches
    void paleta(const Paleta& p) { mudar([&] { paleta_ = p; }); }
    void dpi(UINT d) { mudar([&] { dpi_ = d; }); }
    void redesenhar() { mudar([] {}); }

private:
    template <class T>
    using P = Microsoft::WRL::ComPtr<T>;

    HWND janela_ = nullptr;
    int l_ = 0, a_ = 0;
    std::thread thread_;
    std::mutex m_;
    std::condition_variable cv_;
    bool fechar_ = false, mudou_ = true, limpar_ = false, tem_nova_ = false;
    std::vector<uint8_t> nova_;
    Aviso aviso_;
    Paleta paleta_ = {};
    double proporcao_ = 16.0 / 9;
    UINT dpi_ = 96;

    template <class F>
    void mudar(F f) {
        {
            std::lock_guard<std::mutex> g(m_);
            f();
            mudou_ = true;
        }
        cv_.notify_one();
    }

    static D2D1_COLOR_F cor(COLORREF c, float alfa = 1) {
        return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, alfa);
    }

    void desenhar() {
        P<ID2D1Factory> d2d;
        P<IDWriteFactory> dw;
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d.GetAddressOf());
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)dw.GetAddressOf());
        P<ID2D1HwndRenderTarget> alvo;
        P<ID2D1Bitmap> bitmap;
        std::vector<uint8_t> atual;
        bool ha_imagem = false, subir = false;
        for (;;) {
            Aviso aviso;
            Paleta paleta;
            double proporcao;
            UINT dpi;
            {
                std::unique_lock<std::mutex> g(m_);
                cv_.wait(g, [this] { return fechar_ || mudou_ || tem_nova_; });
                if (fechar_) return;
                mudou_ = false;
                if (limpar_) ha_imagem = limpar_ = false;
                if (tem_nova_) {
                    atual.swap(nova_);
                    tem_nova_ = false;
                    ha_imagem = subir = true;
                }
                aviso = aviso_;
                paleta = paleta_;
                proporcao = proporcao_;
                dpi = dpi_;
            }
            RECT r = {};
            GetClientRect(janela_, &r);
            const D2D1_SIZE_U tamanho = {(UINT32)r.right, (UINT32)r.bottom};
            if (!d2d || !dw || !tamanho.width || !tamanho.height) continue;
            // The target at 96 DPI: the math is in pixels. Without waiting for the screen refresh: it is Windows that
            // composes the window with the others, and it does not tear.
            if (!alvo) {
                bitmap.Reset();
                if (FAILED(d2d->CreateHwndRenderTarget(
                        D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                                                     D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96),
                        D2D1::HwndRenderTargetProperties(janela_, tamanho, D2D1_PRESENT_OPTIONS_IMMEDIATELY), &alvo))) {
                    Sleep(100);
                    redesenhar();
                    continue;
                }
                subir = ha_imagem;
            }
            const D2D1_SIZE_U antes = alvo->GetPixelSize();
            if (antes.width != tamanho.width || antes.height != tamanho.height) alvo->Resize(tamanho);
            if (subir && atual.size() >= size_t(l_) * a_ * 4) {
                if (!bitmap)
                    alvo->CreateBitmap(D2D1::SizeU(l_, a_),
                                       D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)),
                                       &bitmap);
                if (bitmap) bitmap->CopyFromMemory(nullptr, atual.data(), (UINT32)l_ * 4);
                subir = false;
            }
            alvo->BeginDraw();
            const float w = (float)tamanho.width, h = (float)tamanho.height;
            const bool com_aviso = !aviso.titulo.empty();
            if (ha_imagem && bitmap) {
                alvo->Clear(D2D1::ColorF(0, 0, 0));
                const float iw = std::min(w, (float)(h * proporcao)), ih = std::min(h, (float)(w / proporcao));
                const float x = std::floor((w - iw) / 2), y = std::floor((h - ih) / 2);
                alvo->DrawBitmap(bitmap.Get(), D2D1::RectF(x, y, x + iw, y + ih), com_aviso ? 0.3f : 1.0f,
                                 D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                alvo->Clear(cor(paleta.fundo));
            }
            if (com_aviso) escrever(*alvo.Get(), *dw.Get(), aviso, paleta, w, h, dpi / 96.0f);
            if (alvo->EndDraw() == D2DERR_RECREATE_TARGET) {
                alvo.Reset();
                redesenhar();
            }
        }
    }

    // The notice in the center, with the steps aligned to the left. If it does not fit, it shrinks until it does.
    static void escrever(ID2D1RenderTarget& alvo, IDWriteFactory& dw, const Aviso& a, const Paleta& p, float w, float h, float dpi) {
        P<ID2D1SolidColorBrush> tinta;
        alvo.CreateSolidColorBrush(cor(p.texto), &tinta);
        if (!tinta) return;
        const std::wstring lingua = larga(idioma::atual().codigo);
        for (float escala = dpi;; escala *= 0.92f) {
            const bool ultima = escala < dpi * 0.5f;
            const float largura = std::min(w - 48 * escala, (a.passos.empty() ? 560 : 680) * escala);
            if (largura < 40) return;
            auto linha = [&](const std::wstring& t, float px, DWRITE_FONT_WEIGHT peso, float max, bool centro) {
                P<IDWriteTextFormat> f;
                P<IDWriteTextLayout> l;
                dw.CreateTextFormat(L"Segoe UI", nullptr, peso, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px * escala,
                                    lingua.c_str(), &f);
                if (f) dw.CreateTextLayout(t.c_str(), (UINT32)t.size(), f.Get(), max, 4096, &l);
                if (l && centro) l->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                return l;
            };
            auto altura = [](IDWriteTextLayout* l) {
                DWRITE_TEXT_METRICS m = {};
                if (l) l->GetMetrics(&m);
                return m.height;
            };
            const float recuo = 36 * escala;
            const auto titulo = linha(a.titulo, 24, DWRITE_FONT_WEIGHT_SEMI_BOLD, largura, true);
            const auto texto = linha(a.texto, 15, DWRITE_FONT_WEIGHT_NORMAL, largura, true);
            float total = altura(titulo.Get()) + 8 * escala + altura(texto.Get());
            std::vector<std::pair<P<IDWriteTextLayout>, P<IDWriteTextLayout>>> passos;
            for (const Passo& s : a.passos) {
                passos.push_back({linha(s.titulo, 15, DWRITE_FONT_WEIGHT_SEMI_BOLD, largura - recuo, false),
                                  linha(s.texto, 14, DWRITE_FONT_WEIGHT_NORMAL, largura - recuo, false)});
                total += (passos.size() == 1 ? 24 : 14) * escala + altura(passos.back().first.Get()) + 2 * escala +
                         altura(passos.back().second.Get());
            }
            if (total > h - 24 * escala && !ultima) continue;
            const float x = std::floor((w - largura) / 2);
            float y = std::max(12 * escala, std::floor((h - total) / 2));
            auto por = [&](IDWriteTextLayout* l, float onde, COLORREF c) {
                tinta->SetColor(cor(c));
                if (l) alvo.DrawTextLayout({onde, y}, l, tinta.Get());
            };
            por(titulo.Get(), x, p.texto);
            y += altura(titulo.Get()) + 8 * escala;
            por(texto.Get(), x, p.suave);
            y += altura(texto.Get());
            for (size_t i = 0; i < passos.size(); i++) {
                y += (i ? 14 : 24) * escala;
                const auto n = linha(std::to_wstring(i + 1), 15, DWRITE_FONT_WEIGHT_SEMI_BOLD, recuo, false);
                por(n.Get(), x, p.destaque);
                por(passos[i].first.Get(), x + recuo, p.texto);
                y += altura(passos[i].first.Get()) + 2 * escala;
                por(passos[i].second.Get(), x + recuo, p.suave);
                y += altura(passos[i].second.Get());
            }
            return;
        }
    }
};
