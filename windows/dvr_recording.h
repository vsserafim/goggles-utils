// dvr_recording.h: a recording of Visor's analog DVR, as the MP4 stores it: where each picture is, how long
// it lasts, what its mark says, the colors and the date.
//
// The recorder puts one field in each picture, 640 x 240 for NTSC and 640 x 288 for PAL, in HEVC, and with it
// a mark, which says which lines the field has. The format and the way to read it came from
// Visor-Mods/dvr-decoder, MIT license (mp4.ts, hevc.ts, marks.ts and recording.ts). The file comes from a card, and
// may be cut short or not be what its name says: everything read from it is checked before it is used.

#pragma once

#include "language.h"
#include "ffmpeg_process.h"

#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <utility>

namespace dvr {

// The reason, for whoever chose the file.
struct Erro : std::runtime_error {
    using std::runtime_error::runtime_error;
};

inline Erro corrompido() { return Erro(tr("the MP4 file is corrupted")); }

// --- The marks ------------------------------------------------------------------------------

enum Linhas : uint8_t { DE_CIMA = 0, DE_BAIXO = 1, NENHUMAS = 2 };  // the even ones of the frame, the odd ones, or neither
enum class Tipo : uint8_t { CAMPO, REPETIDA, PRETA, AVISO };        // the notice is the text card at the start, which is not a picture of the flight

struct Marca {
    Linhas linhas = NENHUMAS;
    Tipo tipo = Tipo::CAMPO;
    uint32_t campo = 0, epoca = 0;  // within an epoch, the fields are counted one by one
};

using Marcas = std::vector<std::optional<Marca>>;  // of each picture; a picture may have lost its own

// An HEVC unit inside the file that was read.
struct Unidade {
    const uint8_t* p = nullptr;
    size_t n = 0;
    int tipo() const { return (p[0] >> 1) & 63; }
    bool comeca_imagem() const { return n >= 3 && tipo() < 32 && (p[2] & 0x80); }
};

// The user_data_unregistered SEI of the recorder: the identifier and "1", the lines, the type, the field and the epoch.
inline std::optional<Marca> ler_marca(Unidade u) {
    static constexpr uint8_t UUID[16] = {0xa8, 0x96, 0xe9, 0x84, 0xe1, 0xf1, 0xd6, 0xe5, 0x9b, 0x9c, 0x78, 0xc1, 0xa7, 0x6d, 0x69, 0xaf};
    if (u.n < 39 || u.tipo() != 39 || u.p[2] != 5 || u.p[3] != 35 || memcmp(u.p + 4, UUID, 16) != 0) return {};
    const uint8_t* t = u.p + 20;
    if (t[0] != '1') return {};
    auto hexadecimal = [](const uint8_t* c, uint32_t& v) {
        v = 0;
        for (int i = 0; i < 8; i++) {
            const int d = c[i] >= '0' && c[i] <= '9' ? c[i] - '0' : c[i] >= 'a' && c[i] <= 'f' ? c[i] - 'a' + 10 : -1;
            if (d < 0) return false;
            v = v * 16 + (uint32_t)d;
        }
        return true;
    };
    Marca m;
    if (!hexadecimal(t + 3, m.campo) || !hexadecimal(t + 11, m.epoca)) return {};
    m.linhas = t[1] == '0' ? DE_CIMA : t[1] == '1' ? DE_BAIXO : NENHUMAS;
    m.tipo = t[2] == 'r' ? Tipo::REPETIDA : t[2] == 'b' ? Tipo::PRETA : t[2] == 'i' ? Tipo::AVISO : Tipo::CAMPO;
    return m;
}

// Gathers the marks, with the samples in file order. A mark belongs to the next picture that starts after it.
class LeitorDeMarcas {
public:
    Marcas marcas;

    explicit LeitorDeMarcas(int bytes_do_tamanho) : bytes_do_tamanho_(bytes_do_tamanho) {}

    // False if the units do not fill the sample.
    bool amostra(const uint8_t* p, size_t n) {
        while (n >= (size_t)bytes_do_tamanho_) {
            size_t t = 0;
            for (int i = 0; i < bytes_do_tamanho_; i++) t = t << 8 | p[i];
            p += bytes_do_tamanho_;
            n -= bytes_do_tamanho_;
            if (t > n) return false;
            const Unidade u = {p, t};
            if (auto m = ler_marca(u)) {
                pendente_ = m;
            } else if (u.comeca_imagem()) {
                marcas.push_back(pendente_);
                pendente_.reset();
            }
            p += t;
            n -= t;
        }
        return n == 0;
    }

private:
    int bytes_do_tamanho_;
    std::optional<Marca> pendente_;
};

// --- The colors and the shape of the pixel, in the SPS --------------------------------------

struct Proporcao {
    uint32_t largura = 0, altura = 0;
    explicit operator bool() const { return largura && altura; }
};

// The numbers of ITU-T H.273; 0: the video does not say.
struct Cores {
    int primarias = 0, transferencia = 0, matriz = 0;
    bool faixa_inteira = false;
};

struct Aparencia {
    Proporcao pixel;
    Cores cores;
};

// Bits of a unit, without the bytes that keep it from looking like the start of another. Throws when it goes past the end.
class Bits {
public:
    explicit Bits(Unidade u) {
        int zeros = 0;
        for (size_t i = 2; i < u.n; i++) {
            if (zeros >= 2 && u.p[i] == 3) {
                zeros = 0;
                continue;
            }
            zeros = u.p[i] ? 0 : zeros + 1;
            b_.push_back(u.p[i]);
        }
    }

    uint32_t ler(int n) {
        uint32_t v = 0;
        for (; n > 0; n--, em_++) {
            if (em_ >> 3 >= b_.size()) throw std::out_of_range("SPS");
            v = v << 1 | (b_[em_ >> 3] >> (7 - (em_ & 7)) & 1u);
        }
        return v;
    }

    void pular(int n) {
        for (; n > 32; n -= 32) ler(32);
        ler(n);
    }

    uint32_t exp() {  // unsigned Exp-Golomb
        int zeros = 0;
        while (!ler(1))
            if (++zeros > 31) throw std::out_of_range("SPS");
        return (1u << zeros) - 1 + ler(zeros);
    }

private:
    Bytes b_;
    size_t em_ = 0;
};

// The scaling lists and the reference sets come before what matters, and are just skipped.
inline void pular_escalas(Bits& b) {
    for (int tamanho = 0; tamanho < 4; tamanho++) {
        for (int matriz = 0; matriz < 6; matriz += tamanho == 3 ? 3 : 1) {
            if (!b.ler(1)) {
                b.exp();
                continue;
            }
            if (tamanho > 1) b.exp();
            for (int i = 0; i < std::min(64, 1 << (4 + 2 * tamanho)); i++) b.exp();
        }
    }
}

inline void pular_referencias(Bits& b, int bits_da_ordem) {
    const uint32_t conjuntos = b.exp();
    if (conjuntos > 64) throw std::out_of_range("SPS");
    uint32_t antes = 0;  // how many pictures the previous set has
    for (uint32_t i = 0; i < conjuntos; i++) {
        uint32_t tem = 0;
        if (i && b.ler(1)) {
            b.ler(1);
            b.exp();
            for (uint32_t j = 0; j <= antes; j++)
                if (b.ler(1) || b.ler(1)) tem++;
        } else {
            tem = b.exp();
            tem += b.exp();
            if (tem > 32) throw std::out_of_range("SPS");
            for (uint32_t j = 0; j < tem; j++) {
                b.exp();
                b.ler(1);
            }
        }
        antes = tem;
    }
    if (b.ler(1))
        for (uint32_t n = std::min(b.exp(), 33u); n; n--) b.pular(bits_da_ordem + 1);
}

// What the HEVC SPS says about the appearance; from one that does not say, or cannot be read, nothing.
inline Aparencia ler_aparencia(Unidade sps) {
    static constexpr uint8_t PIXEIS[][2] = {{1, 1},   {12, 11}, {10, 11}, {16, 11}, {40, 33}, {24, 11},  {20, 11}, {32, 11},
                                            {80, 33}, {18, 11}, {15, 11}, {64, 33}, {160, 99}, {4, 3}, {3, 2},   {2, 1}};
    try {
        Aparencia a;
        Bits b(sps);
        b.ler(4);
        const int camadas = (int)b.ler(3);
        b.pular(1 + 96);  // the profile and the level
        std::array<uint32_t, 8> perfil = {}, nivel = {};
        for (int i = 0; i < camadas; i++) {
            perfil[i] = b.ler(1);
            nivel[i] = b.ler(1);
        }
        if (camadas) b.pular(2 * (8 - camadas));
        for (int i = 0; i < camadas; i++) b.pular((perfil[i] ? 88 : 0) + (nivel[i] ? 8 : 0));
        b.exp();
        if (b.exp() == 3) b.ler(1);  // chroma
        b.exp(), b.exp();            // size
        if (b.ler(1)) b.exp(), b.exp(), b.exp(), b.exp();  // crop
        b.exp(), b.exp();                                  // bits per color
        const uint32_t ordem = b.exp() + 4;
        if (ordem > 16) return {};
        for (int i = b.ler(1) ? 0 : camadas; i <= camadas; i++) b.exp(), b.exp(), b.exp();
        for (int i = 0; i < 6; i++) b.exp();  // blocks
        if (b.ler(1) && b.ler(1)) pular_escalas(b);
        b.ler(2);
        if (b.ler(1)) {  // PCM
            b.ler(8);
            b.exp(), b.exp();
            b.ler(1);
        }
        pular_referencias(b, (int)ordem);
        b.ler(2);
        if (!b.ler(1)) return {};  // without the VUI
        if (b.ler(1)) {
            const uint32_t i = b.ler(8);
            if (i == 255) {
                a.pixel.largura = b.ler(16);
                a.pixel.altura = b.ler(16);
            } else if (i >= 1 && i <= std::size(PIXEIS)) {
                a.pixel = {PIXEIS[i - 1][0], PIXEIS[i - 1][1]};
            }
        }
        if (b.ler(1)) b.ler(1);
        if (b.ler(1)) {
            b.ler(3);
            a.cores.faixa_inteira = b.ler(1) != 0;
            if (b.ler(1)) {
                auto cor = [&b] {
                    const int v = (int)b.ler(8);
                    return v == 2 ? 0 : v;  // 2: unspecified
                };
                a.cores.primarias = cor();
                a.cores.transferencia = cor();
                a.cores.matriz = cor();
            }
        }
        return a;
    } catch (const std::out_of_range&) {
        return {};
    }
}

// --- The MP4 --------------------------------------------------------------------------------

// Reads through a window: the samples are many and small, and come in file order.
class Arquivo {
public:
    explicit Arquivo(const std::wstring& caminho)
        : h_(CreateFileW(caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN,
                         nullptr)) {
        LARGE_INTEGER t = {};
        if (h_ == INVALID_HANDLE_VALUE || !GetFileSizeEx(h_, &t)) {
            const DWORD e = GetLastError();
            if (h_ != INVALID_HANDLE_VALUE) CloseHandle(h_);
            throw Erro(formatar(tr("could not open the file (Windows error %lu)"), e));
        }
        tamanho_ = (uint64_t)t.QuadPart;
    }
    ~Arquivo() { CloseHandle(h_); }
    Arquivo(const Arquivo&) = delete;
    Arquivo& operator=(const Arquivo&) = delete;

    uint64_t tamanho() const { return tamanho_; }

    // Valid until the next read.
    const uint8_t* ler(uint64_t onde, size_t n) {
        if (onde > tamanho_ || n > tamanho_ - onde) throw Erro(tr("the file is cut short: copy it from the card again"));
        if (onde < de_ || onde + n > de_ + janela_.size()) {
            janela_.resize((size_t)std::min<uint64_t>(std::max<size_t>(n, JANELA), tamanho_ - onde));
            de_ = onde;
            LARGE_INTEGER p;
            p.QuadPart = (LONGLONG)onde;
            SetFilePointerEx(h_, p, nullptr, FILE_BEGIN);
            for (size_t feito = 0; feito < janela_.size();) {
                DWORD lidos = 0;
                if (!ReadFile(h_, janela_.data() + feito, (DWORD)std::min<size_t>(janela_.size() - feito, 1u << 30), &lidos, nullptr) || !lidos)
                    throw Erro(formatar(tr("could not read the file (Windows error %lu)"), GetLastError()));
                feito += lidos;
            }
        }
        return janela_.data() + (onde - de_);
    }

    // When the file is from, in seconds since 1970.
    int64_t data() const {
        FILETIME f = {};
        GetFileTime(h_, nullptr, nullptr, &f);
        return (int64_t)(((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 10000000) - 11644473600;
    }

private:
    static constexpr size_t JANELA = 4 << 20;
    HANDLE h_;
    uint64_t tamanho_ = 0, de_ = 0;
    Bytes janela_;
};

// An MP4 box, inside the index, which is all in memory. Reading past it throws.
class Caixa {
public:
    Caixa(const uint8_t* p, size_t n, uint32_t tipo = 0) : p_(p), n_(n), tipo_(tipo) {}

    static constexpr uint32_t nome(const char (&s)[5]) {
        return (uint32_t)(uint8_t)s[0] << 24 | (uint32_t)(uint8_t)s[1] << 16 | (uint32_t)(uint8_t)s[2] << 8 | (uint8_t)s[3];
    }

    uint32_t tipo() const { return tipo_; }
    size_t tamanho() const { return n_; }
    const uint8_t* bytes(size_t onde, size_t n) const {
        if (onde > n_ || n > n_ - onde) throw corrompido();
        return p_ + onde;
    }
    uint32_t u8(size_t onde) const { return *bytes(onde, 1); }
    uint32_t u16(size_t onde) const { return u8(onde) << 8 | u8(onde + 1); }
    uint32_t u32(size_t onde) const { return u16(onde) << 16 | u16(onde + 2); }
    uint64_t u64(size_t onde) const { return (uint64_t)u32(onde) << 32 | u32(onde + 4); }

    // The ones inside, from a given point on.
    std::vector<Caixa> filhas(size_t de = 0) const {
        std::vector<Caixa> r;
        while (de + 8 <= n_) {
            uint64_t t = u32(de);
            size_t cabecalho = 8;
            if (t == 1) {
                t = u64(de + 8);
                cabecalho = 16;
            } else if (t == 0) {
                t = n_ - de;
            }
            if (t < cabecalho || t > n_ - de) break;
            r.emplace_back(p_ + de + cabecalho, (size_t)t - cabecalho, u32(de + 4));
            de += (size_t)t;
        }
        return r;
    }

    std::optional<Caixa> achar(uint32_t tipo, size_t de = 0) const {
        for (const Caixa& c : filhas(de))
            if (c.tipo_ == tipo) return c;
        return {};
    }

    Caixa exigir(uint32_t tipo) const {
        if (auto c = achar(tipo)) return *c;
        throw corrompido();
    }

private:
    const uint8_t* p_;
    size_t n_;
    uint32_t tipo_;
};

// The index of the file, the moov box, copied: it is at the start or at the end.
inline Bytes ler_indice(Arquivo& f) {
    bool em_pedacos = false;
    for (uint64_t onde = 0; onde + 8 <= f.tamanho();) {
        const size_t n = (size_t)std::min<uint64_t>(16, f.tamanho() - onde);
        const Caixa c(f.ler(onde, n), n);
        uint64_t t = c.u32(0);
        const uint32_t tipo = c.u32(4);
        int cabecalho = 8;
        if (t == 1 && n == 16) {
            t = c.u64(8);
            cabecalho = 16;
        } else if (t == 0) {
            t = f.tamanho() - onde;
        }
        if (t < (uint64_t)cabecalho || t > f.tamanho() - onde) break;
        em_pedacos = em_pedacos || tipo == Caixa::nome("moof");
        if (tipo == Caixa::nome("moov")) {
            if (t > 512u << 20) throw corrompido();
            const uint8_t* p = f.ler(onde + cabecalho, (size_t)t - cabecalho);
            return Bytes(p, p + (t - cabecalho));
        }
        onde += t;
    }
    throw Erro(em_pedacos ? tr("this is a fragmented MP4, not a goggles recording")
                          : tr("there is no MP4 index: either this is not an MP4, or the recording did not finish properly"));
}

struct Amostra {
    uint64_t onde = 0;
    uint32_t tamanho = 0, dura = 0;
};

inline std::vector<Amostra> ler_amostras(const Caixa& tabela, uint64_t tamanho_do_arquivo) {
    const Caixa tamanhos = tabela.exigir(Caixa::nome("stsz")), pedacos = tabela.exigir(Caixa::nome("stsc")),
                duracoes = tabela.exigir(Caixa::nome("stts"));
    const auto curta = tabela.achar(Caixa::nome("stco"));
    const Caixa lugares = curta ? *curta : tabela.exigir(Caixa::nome("co64"));

    const uint32_t todas_de = tamanhos.u32(4), n = tamanhos.u32(8);
    if (!n) throw Erro(tr("the file has no pictures"));
    if (todas_de ? n > tamanho_do_arquivo / todas_de : n > tamanhos.tamanho() / 4) throw corrompido();
    std::vector<Amostra> r(n);
    for (uint32_t i = 0; i < n; i++) r[i].tamanho = todas_de ? todas_de : tamanhos.u32(12 + 4 * (size_t)i);

    // Each row applies from its own chunk up to that of the next row.
    const uint32_t linhas = pedacos.u32(4), n_pedacos = lugares.u32(4);
    size_t i = 0;
    for (uint32_t l = 0; l < linhas && i < n; l++) {
        const size_t em = 8 + 12 * (size_t)l;
        const uint32_t primeiro = pedacos.u32(em), por_pedaco = pedacos.u32(em + 4);
        const uint64_t fim = l + 1 < linhas ? pedacos.u32(em + 12) : (uint64_t)n_pedacos + 1;
        if (primeiro < 1 || fim < primeiro || !por_pedaco) throw corrompido();
        for (uint64_t p = primeiro; p < fim && p <= n_pedacos && i < n; p++) {
            uint64_t onde = curta ? lugares.u32(8 + 4 * (size_t)(p - 1)) : lugares.u64(8 + 8 * (size_t)(p - 1));
            for (uint32_t k = 0; k < por_pedaco && i < n; k++, i++) {
                if (onde > tamanho_do_arquivo || r[i].tamanho > tamanho_do_arquivo - onde)
                    throw Erro(tr("the file is cut short: copy it from the card again"));
                r[i].onde = onde;
                onde += r[i].tamanho;
            }
        }
    }
    if (i != n) throw corrompido();

    i = 0;
    uint32_t dura = 0;
    for (uint32_t l = 0; l < duracoes.u32(4) && i < n; l++) {
        dura = duracoes.u32(12 + 8 * (size_t)l);
        for (uint32_t k = duracoes.u32(8 + 8 * (size_t)l); k && i < n; k--) r[i++].dura = dura;
    }
    for (; i < n; i++) r[i].dura = dura;

    if (const auto ordem = tabela.achar(Caixa::nome("ctts")))
        for (uint32_t l = 0; l < ordem->u32(4); l++)
            if (ordem->u32(12 + 8 * (size_t)l)) throw Erro(tr("the pictures are out of order, which the Visor DVR never does"));
    return r;
}

// --- The recording --------------------------------------------------------------------------

// How many fields each picture lasts: the smallest step between two is one field.
struct Duracoes {
    std::vector<uint32_t> campos;
    uint32_t passo = 1;
};

inline Duracoes contar_campos(const std::vector<Amostra>& amostras) {
    static constexpr uint64_t MAXIMO = 60 * 60 * 60 * 24;  // one day of fields: beyond that, the times are wrong
    Duracoes d;
    d.campos.assign(amostras.size(), 1);
    uint32_t passo = 0;
    for (size_t i = 0; i + 1 < amostras.size(); i++)
        if (amostras[i].dura && (!passo || amostras[i].dura < passo)) passo = amostras[i].dura;
    if (!passo) return d;
    d.passo = passo;
    uint64_t total = 1;
    for (size_t i = 0; i + 1 < amostras.size(); i++) {
        // nearbyint rounds a half to even, like the round of Python in the original.
        d.campos[i] = std::max(1u, (uint32_t)std::nearbyint((double)amostras[i].dura / passo));
        total += d.campos[i];
        if (total > MAXIMO) throw corrompido();
    }
    return d;
}

inline constexpr int64_t RELOGIO_CERTO = 1577836800;  // 2020: before that, the clock of the goggles had not been set

struct Gravacao {
    int largura = 0, altura = 0;  // of one field
    uint32_t escala = 1;          // time units per second
    Duracoes duracoes;
    Marcas marcas;
    Proporcao pixel;
    Cores cores;
    int64_t feita_em = 0;  // in seconds since 1970; 0: unknown

    size_t imagens() const { return marcas.size(); }
    bool tem_marcas() const {
        return std::any_of(marcas.begin(), marcas.end(), [](const std::optional<Marca>& m) { return m.has_value(); });
    }
};

struct Descricao {  // of the video track
    int largura = 0, altura = 0, bytes_do_tamanho = 4;
    Aparencia aparencia;
};

inline Descricao ler_descricao(const Caixa& stsd) {
    const auto entradas = stsd.filhas(8);
    if (stsd.u32(4) != 1 || entradas.empty()) throw corrompido();
    const Caixa& e = entradas[0];
    Descricao d;
    d.largura = (int)e.u16(24);
    d.altura = (int)e.u16(26);
    if (e.tipo() != Caixa::nome("hvc1") && e.tipo() != Caixa::nome("hev1"))
        throw Erro(d.altura == 480 || d.altura == 576 ? tr("this is not HEVC, and it has the full height: it looks already converted")
                                                      : tr("this is not HEVC: the Visor analog DVR records in HEVC"));
    if ((d.altura != 240 && d.altura != 288) || d.largura < 16 || d.largura > 4096 || d.largura % 2)
        throw Erro(formatar(tr("this is a %d × %d video, and a recording of fields has 240 or 288 lines"), d.largura, d.altura));
    const auto config = e.achar(Caixa::nome("hvcC"), 78);
    if (!config) throw corrompido();
    d.bytes_do_tamanho = (int)(config->u8(21) & 3) + 1;
    size_t em = 23;
    for (uint32_t listas = config->u8(22); listas; listas--) {
        const uint32_t tipo = config->u8(em) & 63;
        uint32_t n = config->u16(em + 1);
        for (em += 3; n; n--) {
            const size_t t = config->u16(em);
            const Unidade u = {config->bytes(em + 2, t), t};
            if (tipo == 33) d.aparencia = ler_aparencia(u);
            em += 2 + t;
        }
    }
    if (const auto p = e.achar(Caixa::nome("pasp"), 78); p && p->u32(0) && p->u32(4)) d.aparencia.pixel = {p->u32(0), p->u32(4)};
    if (!d.aparencia.pixel) d.aparencia.pixel = {1, 2};
    return d;
}

// Reads the index and the mark of each picture. andar receives from 0 to 1; to give up midway, it throws.
inline Gravacao abrir_gravacao(const std::wstring& caminho, const std::function<void(double)>& andar) {
    Arquivo f(caminho);
    const Bytes indice = ler_indice(f);
    std::optional<Caixa> midia;
    for (const Caixa& c : Caixa(indice.data(), indice.size()).filhas()) {
        if (c.tipo() != Caixa::nome("trak") || midia) continue;
        const auto m = c.achar(Caixa::nome("mdia"));
        const auto quem = m ? m->achar(Caixa::nome("hdlr")) : std::nullopt;
        if (quem && quem->u32(8) == Caixa::nome("vide")) midia = m;
    }
    if (!midia) throw Erro(tr("the file has no video"));
    const Caixa cabecalho = midia->exigir(Caixa::nome("mdhd")), tabela = midia->exigir(Caixa::nome("minf")).exigir(Caixa::nome("stbl"));
    const bool longo = cabecalho.u8(0) == 1;

    const Descricao d = ler_descricao(tabela.exigir(Caixa::nome("stsd")));
    const std::vector<Amostra> amostras = ler_amostras(tabela, f.tamanho());
    Gravacao g;
    g.largura = d.largura;
    g.altura = d.altura;
    g.pixel = d.aparencia.pixel;
    g.cores = d.aparencia.cores;
    g.escala = cabecalho.u32(longo ? 20 : 12);
    if (!g.escala) throw corrompido();
    // The date of the MP4 counts from 1904. Without it, that of the file is used.
    const int64_t no_mp4 = (int64_t)(longo ? cabecalho.u64(4) : cabecalho.u32(4)) - 2082844800;
    for (const int64_t t : {f.data(), no_mp4})
        if (t > RELOGIO_CERTO && t < 253402300800) g.feita_em = t;
    g.duracoes = contar_campos(amostras);

    LeitorDeMarcas leitor(d.bytes_do_tamanho);
    for (size_t i = 0; i < amostras.size(); i++) {
        if (!leitor.amostra(f.ler(amostras[i].onde, amostras[i].tamanho), amostras[i].tamanho))
            throw Erro(formatar(tr("picture %zu is corrupted"), i + 1));
        if (i % 256 == 0) andar((double)i / amostras.size());
    }
    g.marcas = std::move(leitor.marcas);
    if (g.imagens() != amostras.size())
        throw Erro(formatar(tr("the video has %zu pictures, but the MP4 index has %zu"), g.imagens(), amostras.size()));
    return g;
}

}  // namespace dvr
