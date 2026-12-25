// ffmpeg_process.h: ffmpeg/ffmpeg.exe, next to the executable, which decodes, encodes and records in a
// separate process, with the video through a pipe. It is shared by LiveView and DVR.

#pragma once

#include "language.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using Bytes = std::vector<uint8_t>;

inline std::wstring pasta_do_executavel() {
    wchar_t c[MAX_PATH * 2] = {};
    GetModuleFileNameW(nullptr, c, (DWORD)std::size(c));
    const std::wstring s = c;
    return s.substr(0, s.find_last_of(L'\\'));
}

inline std::wstring caminho_do_ffmpeg() { return pasta_do_executavel() + L"\\ffmpeg\\ffmpeg.exe"; }

// ffmpeg dies together with the app, even if the app crashes: Windows closes this object along with the process.
inline HANDLE grupo_de_processos() {
    static const HANDLE grupo = [] {
        HANDLE g = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = {};
        l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(g, JobObjectExtendedLimitInformation, &l, sizeof l);
        return g;
    }();
    return grupo;
}

// One argument on the Windows command line, the way CommandLineToArgvW reads it back.
inline std::wstring citar(const std::wstring& a) {
    if (!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
    std::wstring r = L"\"";
    size_t barras = 0;
    for (wchar_t c : a) {
        if (c == L'\\') {
            barras++;
            continue;
        }
        r.append(c == L'"' ? barras * 2 + 1 : barras, L'\\');
        barras = 0;
        r += c;
    }
    r.append(barras * 2, L'\\');
    return r + L"\"";
}

// An ffmpeg with its input through a queue of ours: live, whoever offers never waits for it; with a file, they do.
class Ffmpeg {
public:
    std::function<void(const std::string&)> ao_reclamar = [](const std::string&) {};  // each of its error lines
    double processador = 1;  // the part of the processor, of all its cores, that ffmpeg can use

    ~Ffmpeg() {
        matar();
        esperar(5000);
    }

    bool abrir(const std::vector<std::wstring>& argumentos, bool com_saida, std::string& erro) {
        const std::wstring exe = caminho_do_ffmpeg();
        if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
            erro = formatar(tr("%s is missing: reinstall Goggles Utils"), utf8(exe).c_str());
            return false;
        }
        std::wstring linha = citar(exe);
        for (const std::wstring& a : argumentos) linha += L" " + citar(a);
        SECURITY_ATTRIBUTES herda = {sizeof herda, nullptr, TRUE};
        HANDLE ent_dele = nullptr, sai_dele = nullptr, err_dele = nullptr;
        bool ok = CreatePipe(&ent_dele, &entrada_, &herda, 1 << 20) && CreatePipe(&erros_, &err_dele, &herda, 0);
        if (ok && com_saida) ok = CreatePipe(&saida_, &sai_dele, &herda, 4 << 20) != FALSE;
        if (ok && !com_saida) {
            sai_dele = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &herda, OPEN_EXISTING, 0, nullptr);
            ok = sai_dele != INVALID_HANDLE_VALUE;
        }
        DWORD falha = ok ? 0 : GetLastError();
        PROCESS_INFORMATION p = {};
        if (ok) {
            // Only its own three ends are passed to it. Without the list, one ffmpeg would inherit those of the other,
            // and the recording would never see the end of what it receives.
            SIZE_T n = 0;
            InitializeProcThreadAttributeList(nullptr, 1, 0, &n);
            std::vector<uint8_t> lista(n);
            STARTUPINFOEXW si = {};
            si.StartupInfo.cb = sizeof si;
            si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
            si.StartupInfo.hStdInput = ent_dele;
            si.StartupInfo.hStdOutput = sai_dele;
            si.StartupInfo.hStdError = err_dele;
            si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)lista.data();
            HANDLE herdadas[] = {ent_dele, sai_dele, err_dele};
            ok = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &n) != FALSE;
            if (ok) {
                ok = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, herdadas,
                                               sizeof herdadas, nullptr, nullptr) &&
                     CreateProcessW(exe.c_str(), linha.data(), nullptr, nullptr, TRUE,
                                    CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                                    &si.StartupInfo, &p);
                falha = ok ? 0 : GetLastError();
                DeleteProcThreadAttributeList(si.lpAttributeList);
            } else {
                falha = GetLastError();
            }
        }
        for (HANDLE h : {ent_dele, sai_dele, err_dele})
            if (h && h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (!ok) {
            for (HANDLE* h : {&entrada_, &saida_, &erros_}) fechar(*h);
            erro = formatar(tr("could not start ffmpeg (Windows error %lu)"), falha);
            return false;
        }
        AssignProcessToJobObject(grupo_de_processos(), p.hProcess);
        if (processador < 1) limitar_processador(p.hProcess);
        ResumeThread(p.hThread);
        CloseHandle(p.hThread);
        processo_ = p.hProcess;
        escritor_ = std::thread([this] { escrever(); });
        leitor_de_erros_ = std::thread([this] { ler_erros(); });
        return true;
    }

    // False, without keeping anything, if the queue is full or ffmpeg no longer takes input.
    bool oferecer(Bytes b) {
        std::lock_guard<std::mutex> g(m_);
        if (acabou_ || quebrou_ || fila_.size() >= MAX_FILA) return false;
        fila_.push_back(std::move(b));
        cv_.notify_one();
        return true;
    }

    // Waits until there is room for one more; false if ffmpeg no longer takes input.
    bool entregar(Bytes b) {
        std::unique_lock<std::mutex> g(m_);
        ha_lugar_.wait(g, [this] { return acabou_ || quebrou_ || fila_.size() < MAX_ENTREGUES; });
        if (acabou_ || quebrou_) return false;
        fila_.push_back(std::move(b));
        cv_.notify_one();
        return true;
    }

    // With nothing more to send: ffmpeg receives what is in the queue, and then the end of the input.
    void encerrar_entrada() {
        std::lock_guard<std::mutex> g(m_);
        acabou_ = true;
        cv_.notify_one();
    }

    // Fills the buffer with what ffmpeg writes; false at the end.
    bool ler(uint8_t* b, size_t n) {
        while (n) {
            DWORD lidos = 0;
            if (!ReadFile(saida_, b, (DWORD)std::min<size_t>(n, 1 << 22), &lidos, nullptr) || !lidos) return false;
            b += lidos;
            n -= lidos;
        }
        return true;
    }

    void matar() {
        if (processo_) TerminateProcess(processo_, 1);
        std::lock_guard<std::mutex> g(m_);
        acabou_ = true;
        fila_.clear();
        cv_.notify_one();
        ha_lugar_.notify_one();
    }

    bool saiu(DWORD prazo_ms) const { return !processo_ || WaitForSingleObject(processo_, prazo_ms) == WAIT_OBJECT_0; }

    // Waits for it to exit, and kills it if it goes over the time limit. Returns the exit code.
    DWORD esperar(DWORD prazo_ms) {
        DWORD codigo = 1;
        if (processo_) {
            if (WaitForSingleObject(processo_, prazo_ms) == WAIT_TIMEOUT) {
                matar();
                WaitForSingleObject(processo_, 5000);
            }
            GetExitCodeProcess(processo_, &codigo);
        }
        if (escritor_.joinable()) escritor_.join();
        if (leitor_de_erros_.joinable()) leitor_de_erros_.join();
        for (HANDLE* h : {&processo_, &limite_, &entrada_, &saida_, &erros_}) fechar(*h);
        return codigo;
    }

    uint64_t escritas() const { return escritas_; }

private:
    static constexpr size_t MAX_FILA = 240;     // ~4 s at 60 units per second
    static constexpr size_t MAX_ENTREGUES = 8;  // whole frames, uncompressed
    HANDLE processo_ = nullptr, limite_ = nullptr, entrada_ = nullptr, saida_ = nullptr, erros_ = nullptr;
    std::thread escritor_, leitor_de_erros_;
    std::mutex m_;
    std::condition_variable cv_, ha_lugar_;
    std::deque<Bytes> fila_;
    bool acabou_ = false, quebrou_ = false;
    std::atomic<uint64_t> escritas_{0};

    static void fechar(HANDLE& h) {
        if (h) CloseHandle(h);
        h = nullptr;
    }

    // In a group of its own, inside the one for all. If Windows does not accept it, ffmpeg is left without the limit.
    void limitar_processador(HANDLE processo) {
        limite_ = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_CPU_RATE_CONTROL_INFORMATION c = {};
        c.ControlFlags = JOB_OBJECT_CPU_RATE_CONTROL_ENABLE | JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;
        c.CpuRate = (DWORD)(std::clamp(processador, 0.01, 1.0) * 10000);
        if (SetInformationJobObject(limite_, JobObjectCpuRateControlInformation, &c, sizeof c)) AssignProcessToJobObject(limite_, processo);
    }

    void escrever() {
        for (;;) {
            Bytes b;
            {
                std::unique_lock<std::mutex> g(m_);
                cv_.wait(g, [this] { return acabou_ || !fila_.empty(); });
                if (fila_.empty()) break;
                b = std::move(fila_.front());
                fila_.pop_front();
                ha_lugar_.notify_one();
            }
            size_t feito = 0;
            DWORD n = 0;
            while (feito < b.size() && WriteFile(entrada_, b.data() + feito, (DWORD)(b.size() - feito), &n, nullptr)) feito += n;
            if (feito < b.size()) {
                std::lock_guard<std::mutex> g(m_);
                quebrou_ = true;
                fila_.clear();
                ha_lugar_.notify_one();
                break;
            }
            escritas_++;
        }
        fechar(entrada_);
    }

    void ler_erros() {
        std::string linha;
        char b[1024];
        DWORD n = 0;
        while (ReadFile(erros_, b, sizeof b, &n, nullptr) && n) {
            linha.append(b, n);
            size_t p;
            while ((p = linha.find('\n')) != std::string::npos) {
                std::string l = linha.substr(0, p);
                linha.erase(0, p + 1);
                while (!l.empty() && l.back() == '\r') l.pop_back();
                if (!l.empty()) ao_reclamar(l);
            }
        }
        if (!linha.empty()) ao_reclamar(linha);
    }
};
