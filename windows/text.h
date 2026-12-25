// text.h: what all of the Windows side of Goggles Utils uses: text between UTF-8 and UTF-16, and the clock.
//
// The texts the user reads are in UTF-8, and build.ps1 compiles with /utf-8.

#pragma once

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cwctype>
#include <initializer_list>
#include <string>

// --- Text -----------------------------------------------------------------------------------

// With the printf that accepts %1$s and %2$d: a translation can change the order of the values.
inline std::string formatar(const char* fmt, ...) {
    va_list a, b;
    va_start(a, fmt);
    va_copy(b, a);
    const int n = _vscprintf_p(fmt, a);
    std::string s((size_t)std::max(n, 0) + 1, '\0');
    if (n > 0) _vsprintf_p(s.data(), s.size(), fmt, b);
    va_end(b);
    va_end(a);
    s.pop_back();
    return s;
}

inline std::string utf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

inline std::wstring larga(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

inline std::wstring minusculas(std::wstring s) {
    for (wchar_t& c : s) c = (wchar_t)std::towlower(c);
    return s;
}

inline std::string hex_hr(HRESULT hr) { return formatar("0x%08lx", (unsigned long)hr); }

// Whom to talk to, in writing: one of the names and, for a test receiver, @H:P after it. Returns the position of the
// name, or -1, without touching the host and the port. Without the @H:P, they are left empty: it is the real goggles.
inline int ler_ponta(const std::string& s, std::initializer_list<const char*> nomes, std::string& host, int& porta) {
    const size_t a = s.find('@');
    std::string h;
    int p = 0;
    if (a != std::string::npos) {
        const size_t c = s.rfind(':');
        if (c == std::string::npos || c < a + 2) return -1;
        h = s.substr(a + 1, c - a - 1);
        p = atoi(s.c_str() + c + 1);
        if (p < 1 || p > 65535) return -1;
    }
    int i = 0;
    for (const char* n : nomes) {
        if (s.compare(0, a, n) == 0) {
            host = h;
            porta = p;
            return i;
        }
        i++;
    }
    return -1;
}

// --- Time ----------------------------------------------------------------------------------

inline double agora() {
    static const double freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return double(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / freq;
}
