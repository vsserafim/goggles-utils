// dvr_power.h: the power limit of the DVR conversion, for a PC on a UPS or on a portable battery, which cut
// the power if the PC draws too much. The brake reads the watts of the NVIDIA card and sets how many fields are
// converted per second, so that the card stays within the limit. It does not ask for administrator rights, nor touch
// the rest of the PC.

#pragma once

#include "ffmpeg_process.h"

#include <memory>
#include <optional>

namespace dvr {

// The power draw of the NVIDIA cards, through NVML, which comes with the driver. They are all added up: there is only one outlet.
class Medidor {
public:
    Medidor() {
        dll_ = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll_) return;
        const auto iniciar = funcao<int (*)()>("nvmlInit_v2");
        const auto quantas = funcao<int (*)(unsigned*)>("nvmlDeviceGetCount_v2");
        const auto achar = funcao<int (*)(unsigned, void**)>("nvmlDeviceGetHandleByIndex_v2");
        encerrar_ = funcao<int (*)()>("nvmlShutdown");
        potencia_ = funcao<int (*)(void*, unsigned*)>("nvmlDeviceGetPowerUsage");
        if (!iniciar || !quantas || !achar || !encerrar_ || !potencia_ || iniciar()) return;
        iniciada_ = true;
        unsigned n = 0;
        quantas(&n);
        for (unsigned i = 0; i < n; i++)
            if (void* placa = nullptr; !achar(i, &placa)) placas_.push_back(placa);
    }

    ~Medidor() {
        if (iniciada_) encerrar_();
        if (dll_) FreeLibrary(dll_);
    }

    Medidor(const Medidor&) = delete;
    Medidor& operator=(const Medidor&) = delete;

    // The average of the last second; nothing, if no card reports it.
    std::optional<double> watts() const {
        double soma = 0;
        bool alguma = false;
        for (void* placa : placas_) {
            unsigned mw = 0;
            if (potencia_(placa, &mw)) continue;
            soma += mw / 1000.0;
            alguma = true;
        }
        return alguma ? std::optional<double>(soma) : std::nullopt;
    }

private:
    HMODULE dll_ = nullptr;
    int (*encerrar_)() = nullptr;
    int (*potencia_)(void*, unsigned*) = nullptr;
    bool iniciada_ = false;
    std::vector<void*> placas_;

    template <class F>
    F funcao(const char* nome) const {
        return (F)(void*)GetProcAddress(dll_, nome);
    }
};

inline constexpr int WATTS_DE_FABRICA = 250;            // a high-end card can draw much more
inline constexpr double PROCESSADOR_NO_LIMITE = 0.125;  // the share of the processor that each of the two ffmpeg can use, with a limit
inline constexpr double MENOR_RITMO = 2, MAIOR_RITMO = 1000;  // fields per second

// The rate after a measurement. It corrects only a little at a time, because the measurement is the average of
// 1 s, and arrives late; and it goes down faster than it goes up.
inline double ritmo_seguinte(double ritmo, double watts, double limite) {
    return std::clamp(ritmo * std::clamp(std::pow(limite / std::max(watts, 1.0), 0.4), 0.7, 1.05), MENOR_RITMO, MAIOR_RITMO);
}

class Freio {
public:
    // limite: the watts of the card; 0, no limit.
    explicit Freio(int limite) : limite_(limite) {
        if (!limite_) return;
        medidor_ = std::make_unique<Medidor>();
        if (!medidor_->watts()) ritmo_ = SEM_MEDIDA;
        espera_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!espera_) espera_ = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
        vez_ = medido_ = agora();
    }

    ~Freio() {
        if (espera_) CloseHandle(espera_);
    }

    Freio(const Freio&) = delete;
    Freio& operator=(const Freio&) = delete;

    // Before each field: waits for its turn, at the rate that fits the limit.
    void segurar() {
        if (!limite_) return;
        const double t = agora();
        if (t - medido_ >= ENTRE_MEDIDAS) {
            medido_ = t;
            if (const auto w = medidor_->watts()) ritmo_ = ritmo_seguinte(ritmo_, *w, limite_);
        }
        vez_ = std::max(vez_ + 1 / ritmo_, t - ATRASO);  // after falling behind, it does not rush to make up for it
        if (vez_ <= t) return;
        LARGE_INTEGER quando;
        quando.QuadPart = -(LONGLONG)((vez_ - t) * 1e7);
        SetWaitableTimerEx(espera_, &quando, 0, nullptr, nullptr, nullptr, 0);
        WaitForSingleObject(espera_, 1000);
    }

private:
    static constexpr double ENTRE_MEDIDAS = 0.25, ATRASO = 0.02;
    static constexpr double SEM_MEDIDA = 60;  // for a card that does not report its power draw, the speed of the video itself

    int limite_;
    std::unique_ptr<Medidor> medidor_;
    HANDLE espera_ = nullptr;
    double ritmo_ = 10;  // starts low: the power draw climbs to the limit, instead of coming down to it
    double vez_ = 0, medido_ = 0;
};

}  // namespace dvr
