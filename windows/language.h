// language.h: the translation of the texts people read. In the code they are in English, inside tr(), and the
// other languages come from translations/*.po, which translations.ps1 checks and turns into translation_tables.h when
// compiling. What a .po does not have yet comes out in English.
//
//   tr("text")                      the translation; works for "text" and for L"text"
//   tr_c("context", "text")         the same English word, with different translations depending on the place
//   tr_n("%d file", "%d files", n)  the singular and the plural, by the rule of the language
//   N_("text")                      only marks the text of a table, which is translated when used, with tr(tabela[i])
//
// A sentence goes whole into one tr(), with formatar(tr("%s did not open"), nome), and never in pieces added up: the
// word order changes from one language to another, and the translation can change that of the values, with %1$s and %2$d.
//
// The language is the one of --lang, or the one chosen in the window, or the first Windows one available here, or English.

#pragma once

#include "text.h"

#include <string_view>
#include <unordered_map>

#define N_(texto) texto

namespace idioma {

struct Traducao {
    const char* chave;      // the text in English, with the context and a \004 in front, if any
    const char* textos[3];  // one per plural form of the language; without a plural, only the first
};

struct Lingua {
    const char* codigo;      // the Windows one: "pt-BR"
    const wchar_t* nome;     // in the language itself: "Português (Brasil)"
    char decimal;
    int (*plural)(unsigned long long n);  // which of the forms
    const Traducao* tabela;
    size_t quantas;
};

inline int plural_de_um(unsigned long long n) { return n != 1; }       // English, Spanish, Italian and German
inline int plural_do_zero(unsigned long long n) { return n > 1; }      // Brazilian Portuguese and French: 0 is singular
inline int plural_polones(unsigned long long n) {
    return n == 1 ? 0 : n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14) ? 1 : 2;
}

}  // namespace idioma

#include "translation_tables.h"  // idioma::LINGUAS, from translations.ps1; the first one is English

namespace idioma {

inline const wchar_t* CHAVE_DO_REGISTRO = L"Software\\Goggles Utils";
inline const wchar_t* AJUSTE = L"Idioma";

// By the code, or just by its beginning: "pt" and "pt-PT" give "pt-BR". If there is none, -1.
inline int achar(std::wstring codigo) {
    codigo = minusculas(codigo.substr(0, codigo.find_first_of(L"-_")));
    for (size_t i = 0; i < std::size(LINGUAS); i++) {
        const std::wstring c = minusculas(larga(LINGUAS[i].codigo));
        if (c.substr(0, c.find(L'-')) == codigo) return (int)i;
    }
    return -1;
}

inline int do_windows() {
    wchar_t lista[512] = {};
    ULONG n = 0, t = (ULONG)std::size(lista);
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME, &n, lista, &t))
        for (const wchar_t* l = lista; *l; l += wcslen(l) + 1)
            if (const int i = achar(l); i >= 0) return i;
    return 0;
}

inline int escolhida_antes() {
    wchar_t codigo[32] = {};
    DWORD t = sizeof codigo;
    if (RegGetValueW(HKEY_CURRENT_USER, CHAVE_DO_REGISTRO, AJUSTE, RRF_RT_REG_SZ, nullptr, codigo, &t) != ERROR_SUCCESS || !*codigo) return -1;
    return achar(codigo);
}

struct Estado {
    int qual = 0;
    std::unordered_map<std::string_view, const Traducao*> estreitas;
    std::unordered_map<std::wstring, std::wstring> largas;  // the form goes at the end of the key

    explicit Estado(int i) { usar(i); }

    void usar(int i) {
        qual = i;
        estreitas.clear();
        largas.clear();
        const Lingua& l = LINGUAS[i];
        for (size_t k = 0; k < l.quantas; k++) {
            const Traducao& t = l.tabela[k];
            estreitas[t.chave] = &t;
            for (int f = 0; f < 3 && t.textos[f]; f++) largas[larga(t.chave) + wchar_t(1 + f)] = larga(t.textos[f]);
        }
    }

    const char* achar(std::string_view chave, int forma) const {
        const auto i = estreitas.find(chave);
        return i == estreitas.end() ? nullptr : i->second->textos[forma];
    }

    const wchar_t* achar(const std::wstring& chave, int forma) const {
        const auto i = largas.find(chave + wchar_t(1 + forma));
        return i == largas.end() ? nullptr : i->second.c_str();
    }
};

inline Estado& estado() {
    static Estado e([] {
        const int i = escolhida_antes();
        return i >= 0 ? i : do_windows();
    }());
    return e;
}

inline const Lingua& atual() { return LINGUAS[estado().qual]; }

// Only when opening, before the other threads: what tr() has already returned is no longer valid.
inline bool usar(const std::wstring& codigo) {
    const int i = achar(codigo);
    if (i >= 0) estado().usar(i);
    return i >= 0;
}

}  // namespace idioma

inline const char* tr(const char* texto) {
    const char* t = idioma::estado().achar(std::string_view(texto), 0);
    return t ? t : texto;
}

inline const wchar_t* tr(const wchar_t* texto) {
    const wchar_t* t = idioma::estado().achar(std::wstring(texto), 0);
    return t ? t : texto;
}

inline const char* tr_c(const char* contexto, const char* texto) {
    const char* t = idioma::estado().achar(std::string_view(std::string(contexto) + '\004' + texto), 0);
    return t ? t : texto;
}

inline const wchar_t* tr_c(const wchar_t* contexto, const wchar_t* texto) {
    const wchar_t* t = idioma::estado().achar(std::wstring(contexto) + L'\004' + texto, 0);
    return t ? t : texto;
}

inline const char* tr_n(const char* um, const char* varios, unsigned long long n) {
    const char* t = idioma::estado().achar(std::string_view(um), idioma::atual().plural(n));
    return t ? t : n == 1 ? um : varios;
}

inline const wchar_t* tr_n(const wchar_t* um, const wchar_t* varios, unsigned long long n) {
    const wchar_t* t = idioma::estado().achar(std::wstring(um), idioma::atual().plural(n));
    return t ? t : n == 1 ? um : varios;
}
