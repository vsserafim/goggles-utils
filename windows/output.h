// output.h: where VTX sends the video. The engine, in vtx.h, captures, encodes and sets the pace, and hands
// each frame to one of these; the one that knows how to talk to PC Sim, on Visor or on the N3, is visor.h, and
// to PC Display on Tinkerglass, pcdisplay.h.

#pragma once

#include "text.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

inline constexpr int LARGURA = 1920, ALTURA = 1080;  // the frame that the goggles receive, in both

// The outcome of an attempt to connect to the goggles, here and in the LiveView source.
enum Resultado { CONECTADA, TENTAR_DE_NOVO, DESISTIR };

struct Saida {
    std::atomic<bool> caiu{false};

    virtual ~Saida() = default;
    // Waits for the goggles to be ready for the video. desistir interrupts the wait, if it can take long.
    virtual Resultado conectar(int fps, const std::function<bool()>& desistir, std::string& erro) = 0;
    virtual void fechar() = 0;
    // An H.264 access unit in Annex B; inteiro says whether it is an IDR. Returns false if the connection dropped.
    virtual bool mandar(const uint8_t* dados, uint32_t n, bool inteiro) = 0;
    // Whether some frame was left behind, and the goggles only resume at an IDR.
    virtual bool quer_inteiro() { return false; }
    virtual bool bt709() const { return false; }  // the color matrix; without it, BT.601

    virtual std::string descrever() const = 0;  // "connected to ...", for whoever is operating it
    virtual std::string motivo() { return ""; }  // why it dropped, if known
    // Whether the person with the goggles left the receiver. Then the sending stops: connecting again would
    // open it in their face.
    virtual bool encerrada() const { return false; }
    // What the goggles say about what they received since the last time, and the raw lines not shown yet.
    virtual void diagnosticar(std::string& texto, std::vector<std::string>& linhas) = 0;
    virtual std::string resumo() = 0;  // for the end of the sending
};
