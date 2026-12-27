// cli.cpp: the Goggles Utils command line (goggles-utils-cli.exe), to measure, test and check without the app
// window: it lists the sources, saves the power profile, sets up the goggles USB network, runs the VTX sending
// with the log of each frame, receives and records LiveView, converts the recordings of the analog DVR, and runs
// the self-test. The engines are vtx.h, liveview.h and dvr.h, the same as the app's.

#include "dvr.h"
#include "language.h"
#include "liveview.h"
#include "vtx.h"

#include <map>

static std::atomic<std::atomic<bool>*> g_parar{nullptr};

static BOOL WINAPI ao_ctrl_c(DWORD tipo) {
    if (auto* parar = g_parar.load()) *parar = true;
    // Closing the terminal kills the program when this function returns: the time is for finishing the MP4.
    if (tipo != CTRL_C_EVENT && tipo != CTRL_BREAK_EVENT) Sleep(4500);
    return TRUE;
}

static void escrever(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    vprintf(fmt, a);
    va_end(a);
    fflush(stdout);
}

// The commands, options and values that once had Portuguese names: {the current name, the former one}, and both work.
static constexpr const char* NOMES[][2] = {
    {"list", "listar"}, {"power", "energia"}, {"on", "ligar"}, {"off", "desligar"}, {"network", "rede"}, {"setup", "configurar"},
    {"undo", "desfazer"}, {"send", "enviar"}, {"--selftest", "--autoteste"}, {"--lang", "--idioma"},
    // liveview and send
    {"--output", "--saida"}, {"--seconds", "--segundos"},
    // liveview
    {"--record", "--gravar"}, {"--record-after", "--gravar-apos"}, {"--no-image", "--sem-imagem"}, {"--source", "--fonte"},
    // send
    {"--window", "--janela"}, {"--pattern", "--padrao"}, {"--with-frame", "--com-moldura"}, {"--no-pointer", "--sem-cursor"},
    {"--stats", "--com-medidas"}, {"--stats-size", "--tamanho-medidas"}, {"--stats-color", "--cor-medidas"}, {"--target", "--destino"},
    {"--clock", "--relogio"}, {"--log", "--registro"}, {"--no-diagnostics", "--sem-diagnostico"},
    // dvr
    {"--image", "--imagem"}, {"enhanced", "melhorada"}, {"ai", "ia"}, {"--quality", "--qualidade"}, {"--max-size", "--maximo"},
    {"--encoder", "--codificador"}, {"--marks", "--marcas"},
};

static std::string nome_de_agora(const std::string& nome) {
    for (const auto& [agora, antes] : NOMES)
        if (nome == antes) return agora;
    return nome;
}

static int listar() {
    std::wstring nome_placa;
    std::vector<Monitor> lista;
    if (!listar_monitores(nome_placa, lista)) {
        escrever("%s\n", tr("no graphics card found through DXGI"));
        return 1;
    }
    escrever("%s\n", formatar(tr("graphics card 0: %s"), utf8(nome_placa).c_str()).c_str());
    for (size_t i = 0; i < lista.size(); i++) {
        const Monitor& m = lista[i];
        // i18n: a line of the list command: the monitor, its size, its position on the desktop and its refresh rate
        escrever("  %s\n", formatar(m.principal ? tr("monitor %zu: %s, %ld × %ld at (%ld, %ld), %d Hz, primary")
                                               : tr("monitor %zu: %s, %ld × %ld at (%ld, %ld), %d Hz"),
                                   i, utf8(m.nome.empty() ? m.dispositivo : m.nome + L", " + m.dispositivo).c_str(), m.area.right - m.area.left,
                                   m.area.bottom - m.area.top, m.area.left, m.area.top, m.hz).c_str());
    }
    escrever("%s\n", tr("windows (content only, in physical pixels):"));
    std::wstring na_coluna = tr_c(L"window", L"minimized");
    na_coluna.resize(std::max<size_t>(na_coluna.size(), 11), L' ');  // as wide as the size of the others
    const std::string minimizada = utf8(na_coluna);
    for (const JanelaVisivel& j : listar_janelas(true)) {
        if (j.minimizada)
            escrever("  %-24s %s  %s\n", utf8(j.programa).c_str(), minimizada.c_str(), utf8(j.titulo).c_str());
        else
            escrever("  %-24s %4d × %-4d  %s\n", utf8(j.programa).c_str(), j.largura, j.altura, utf8(j.titulo).c_str());
    }
    return 0;
}

static int energia(const std::string& acao) {
    if (acao.empty()) {
        escrever("%s\n", formatar(tr("graphics card power mode for Goggles Utils: %s"), nome_energia(energia_atual())).c_str());
        return 0;
    }
    if (acao != "on" && acao != "off") {
        escrever("%s\n", tr("power: on, off, or nothing to see the current mode"));
        return 2;
    }
    const std::string erro = energia_gravar(acao == "on");
    if (!erro.empty()) {
        escrever("%s\n", erro.c_str());
        return 1;
    }
    escrever("%s\n", formatar(acao == "on" ? tr("Goggles Utils profile saved in the driver, with goggles-utils.exe and goggles-utils-cli.exe: %s; "
                                                "to undo it, goggles-utils-cli power off")
                                           : tr("no Goggles Utils profile in the driver; now: %s"),
                              nome_energia(energia_atual())).c_str());
    return 0;
}

// Without acao, tells how the goggles USB network is; setup and undo ask for UAC. Exits with 0 when the
// network ends up as requested, even if it already was.
static int rede(const std::string& acao) {
    RedeUsb r = rede_usb();
    if (acao.empty()) {
        escrever("%s\n", r.texto.c_str());
        return 0;
    }
    if (acao != "setup" && acao != "undo") {
        escrever("%s\n", tr("network: setup, undo, or nothing to see its current state"));
        return 2;
    }
    const bool configurar = acao == "setup";
    if (configurar == r.configurada || (configurar && !r.pode_configurar())) {
        escrever("%s\n", r.texto.c_str());
        return configurar == r.configurada ? 0 : 1;
    }
    escrever("%s\n", formatar(configurar ? tr("Windows will ask for permission to let netsh set up adapter %d")
                                         : tr("Windows will ask for permission to let netsh return adapter %d to automatic"),
                              r.indice).c_str());
    const std::string erro = rede_usb_mudar(r.indice, configurar);
    if (!erro.empty()) {
        escrever("%s\n", erro.c_str());
        return 1;
    }
    for (int i = 0; i < 20 && (r = rede_usb()).estado == RedeUsb::CONFERINDO; i++) Sleep(250);
    escrever("%s\n", r.texto.c_str());
    return configurar == r.configurada ? 0 : 1;
}

static int g_falhas = 0;

static void confere(bool ok, const char* msg) {
    escrever("  %s %s\n", ok ? "ok  " : "FAIL", msg);
    if (!ok) g_falhas++;
}

static bool igual(RECT a, RECT b) { return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom; }

static liveview::Bytes em_hex(const std::string& h) {
    liveview::Bytes b;
    for (size_t i = 0; i + 1 < h.size(); i += 2) b.push_back((uint8_t)strtoul(h.substr(i, 2).c_str(), nullptr, 16));
    return b;
}

static liveview::Bytes juntar(std::initializer_list<liveview::Bytes> partes) {
    liveview::Bytes r;
    for (const auto& p : partes) r.insert(r.end(), p.begin(), p.end());
    return r;
}

// A piece of video, the way the goggles send it.
static liveview::Bytes pedaco(uint16_t sessao, int parte, int total, uint16_t sequencia, const liveview::Bytes& conteudo) {
    liveview::Bytes m(20);
    liveview::por_le16(&m[0], uint16_t((20 + conteudo.size()) | 0x8000));
    liveview::por_le16(&m[2], sessao);
    liveview::por_le16(&m[4], sequencia);
    m[6] = 2;
    m[7] = liveview::xor_cabecalho(m.data());
    m[17] = uint8_t(total | ((parte & 1) << 7));
    m[18] = uint8_t(parte >> 1);
    m[19] = uint8_t(parte >> 9);
    m.insert(m.end(), conteudo.begin(), conteudo.end());
    return m;
}

// The tests of Goggles3.Core, from the C# app, plus the video that stops and comes back.
static void autoteste_liveview() {
    using namespace liveview;
    constexpr uint16_t SESSAO = 0xdd3a;
    auto receber = [](Protocolo& p, const Bytes& m) { return p.receber(m.data(), m.size()); };
    const Bytes idr = em_hex("0000000165");
    confere(Protocolo(SESSAO).cumprimento() ==
                em_hex("30803add00000057d0e964006400c0051400000a0064006400c005140000640014006400c00514000064000101040a02"),
            "LiveView: the handshake, the same as the original receiver's");
    {
        Protocolo p(SESSAO);
        const Recebido r = receber(p, pedaco(SESSAO, 0, 1, 0x1000, idr));
        confere(r.video == idr && r.recibo && r.recibo->size() == 30 && (*r.recibo)[6] == 4 && le16(&(*r.recibo)[2]) == SESSAO &&
                    le16(&(*r.recibo)[8]) == 0x1000 && (*r.recibo)[7] == xor_cabecalho(r.recibo->data()) && p.bytes_de_video == 5,
                "LiveView: a unit in a single piece comes out whole, with the receipt");
    }
    {
        Protocolo p(SESSAO);
        const Bytes ultimo = pedaco(SESSAO, 1, 2, 0x1008, {3, 4});
        const bool esperou = !receber(p, ultimo).video && !receber(p, ultimo).video;
        const bool montou = receber(p, pedaco(SESSAO, 0, 2, 0x1000, {1, 2})).video == Bytes{1, 2, 3, 4};
        confere(esperou && montou && !receber(p, ultimo).video && p.bytes_de_video == 4,
                "LiveView: pieces out of order are put together, and repeated ones do not count");
    }
    {
        Protocolo p(SESSAO);
        const bool esperou = !receber(p, pedaco(SESSAO, 0, 2, 0xfff8, {1})).video;
        confere(esperou && receber(p, pedaco(SESSAO, 1, 2, 0, {2})).video == Bytes{1, 2},
                "LiveView: a unit that crosses the sequence wraparound is put together");
    }
    {
        Protocolo p(SESSAO);
        bool passou = false;
        for (int onde : {0, 2, 7}) {
            Bytes m = pedaco(SESSAO, 0, 1, 0x1000, idr);
            m[onde] ^= 1;
            passou = passou || receber(p, m).video;
        }
        for (const Bytes& m : {pedaco(SESSAO, 1, 1, 0x1000, idr), pedaco(SESSAO, 0, 0, 0x1000, idr), Bytes(3)})
            passou = passou || receber(p, m).video;
        confere(!passou && p.bytes_de_video == 0, "LiveView: a corrupted header and an impossible piece count are refused");
    }
    {
        Protocolo p(SESSAO);
        bool saiu = false;
        for (int i = 0; i < 50; i++) saiu = saiu || receber(p, pedaco(SESSAO, 0, 2, uint16_t(i * 16), {1})).video;
        saiu = saiu || receber(p, pedaco(SESSAO, 1, 2, 8, {2})).video;
        confere(!saiu && p.incompletas == 19, "LiveView: incomplete units are dropped, and counted");
    }

    const Bytes aud = em_hex("0000000109f0"), sps = em_hex("0000000167640028"), pps = em_hex("0000000168ee3c80"),
                quadro = em_hex("00000001658884"), fatia = em_hex("000001419a02");
    {
        InicioDaGravacao g;
        const bool no_sps = g.comecar(juntar({aud, sps, pps, quadro}), false) == juntar({sps, pps, quadro});
        const bool sem_nada = !g.comecar(juntar({aud, quadro}), true) && !g.comecar(fatia, true);
        g.observar(juntar({sps, pps, quadro}));
        confere(no_sps && sem_nada && g.comecar(juntar({aud, quadro}), false) == juntar({sps, pps, quadro}),
                "recording: starts at the SPS, or at a full picture with the saved SPS and PPS in front");
    }
    {
        InicioDaGravacao g;
        g.observar(juntar({sps, pps, fatia}));
        confere(!g.comecar(fatia, false) && g.comecar(juntar({{0x12, 0x34}, fatia}), true) == juntar({sps, pps, fatia}),
                "recording: video refreshed in strips, with no full picture, starts at any unit after the wait");
        InicioDaGravacao cortado;
        cortado.observar(juntar({fatia, sps}));
        cortado.observar(juntar({pps, fatia}));
        confere(!cortado.comecar(quadro, true), "recording: an SPS cut at the end of a piece is no good");
    }
    confere(tamanho_no_sps(em_hex("000000016764002aacd940780227e5c044000003000400000301e03c60c658")) == Tamanho{1920, 1080} &&
                tamanho_no_sps(em_hex("000000016764003eacd9405a044fde0220000003002000000f03e3c7b2c0")) == Tamanho{1440, 1080} &&
                tamanho_no_sps(em_hex("000000016764002aacd9")) == Tamanho{} && tamanho_no_sps({}) == Tamanho{},
            "LiveView: the picture size from the SPS, and nothing from a cut one");
    confere(citar(L"a b\\") == L"\"a b\\\\\"" && citar(L"a\"b") == L"\"a\\\"b\"" && citar(L"C:\\x.mp4") == L"C:\\x.mp4",
            "ffmpeg: paths with spaces, quotes and a trailing backslash go through whole");

    // A receiver against fake goggles on this same machine: they send one unit per session and go silent.
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    const SOCKET oculos = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    sockaddr_in aqui = {}, dele = {};
    aqui.sin_family = AF_INET;
    aqui.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int n = sizeof aqui;
    const DWORD prazo_ms = 6000;
    setsockopt(oculos, SOL_SOCKET, SO_RCVTIMEO, (const char*)&prazo_ms, sizeof prazo_ms);
    bind(oculos, (sockaddr*)&aqui, sizeof aqui);
    getsockname(oculos, (sockaddr*)&aqui, &n);
    Sessao s;
    s.o.origem.ler("dji@127.0.0.1:" + std::to_string(ntohs(aqui.sin_port)));
    s.o.decodificar = false;
    s.o.segundos = 20;
    std::vector<liveview::Evento> eventos;
    s.avisar = [&](liveview::Evento e, const std::string&) { eventos.push_back(e); };
    std::thread t([&] { s.rodar(); });
    uint8_t m[64];
    auto esperar = [&](int tamanho) {  // the next message of that size: the handshake repeats itself
        for (int i = 0; i < 8; i++) {
            int l = sizeof dele;
            const int r = recvfrom(oculos, (char*)m, sizeof m, 0, (sockaddr*)&dele, &l);
            if (r == tamanho) return true;
            if (r < 0) return false;
        }
        return false;
    };
    uint16_t sessoes[2] = {};
    bool ok = true;
    for (uint16_t& sessao : sessoes) {
        ok = ok && esperar(48);
        sessao = le16(m + 2);
        const Bytes v = pedaco(sessao, 0, 1, 0x1000, idr);
        sendto(oculos, (const char*)v.data(), (int)v.size(), 0, (sockaddr*)&dele, sizeof dele);
        ok = ok && esperar(30) && m[6] == 4;
    }
    s.parar = true;
    t.join();
    closesocket(oculos);
    WSACleanup();
    using E = liveview::Evento;
    confere(ok && sessoes[0] != sessoes[1] && eventos == std::vector<E>{E::AO_VIVO, E::PAROU, E::AO_VIVO, E::INFO},
            "LiveView: shakes hands, receives and confirms; if the video stops, asks again in another session");
}

static void autoteste_saida_do_dvr() {
    using namespace dvr;
    confere(nome_da_saida(L"D:\\DCIM\\VISR_0007_UNPROCESSED.mp4") == L"VISR_0007.mp4" && nome_da_saida(L"visr 8-unprocessed.MP4") == L"visr 8.mp4" &&
                nome_da_saida(L"C:\\a.b\\voo.mov") == L"voo_PROCESSED.mp4" && nome_da_saida(L"UNPROCESSED.mp4") == L"UNPROCESSED_PROCESSED.mp4",
            "DVR: the name of the converted video");
    confere(taxa_que_cabe(10000000, 3597, 60) == 1245 && taxa_que_cabe(100000, 3597, 60) == 0 && taxa_que_cabe(1000, 3597, 60) == 0 &&
                taxa_menor(1000, 12000000, 10000000) == 775 && taxa_menor(1000, 10000001, 10000000) == 929,
            "DVR: the bitrate that fits the requested size, and the next one if it goes over");
}

// A fake card: an idle draw, plus some more per field, read the way NVML gives it, as a 1 s average.
static void autoteste_consumo_do_dvr() {
    using namespace dvr;
    bool cabe = true, chega = true;
    for (const double limite : {150.0, 200.0, 250.0, 300.0}) {
        for (const double por_campo : {0.3, 2.0, 8.0}) {
            double ritmo = 10, maior = 0, watts[4] = {60, 60, 60, 60}, media = 60;
            for (int i = 0; i < 400; i++) {  // 100 s, measured every 0.25 s
                ritmo = ritmo_seguinte(ritmo, media, limite);
                watts[i % 4] = 60 + por_campo * ritmo;
                media = (watts[0] + watts[1] + watts[2] + watts[3]) / 4;
                maior = std::max(maior, media);
            }
            cabe = cabe && maior < limite * 1.1;
            chega = chega && std::abs(media - limite) < limite * 0.02;
        }
    }
    confere(cabe && chega, "DVR: the card's power draw climbs to the limit, and does not exceed it by more than a tenth");
    confere(ritmo_seguinte(MENOR_RITMO, 900, 150) == MENOR_RITMO && ritmo_seguinte(MAIOR_RITMO, 60, 300) == MAIOR_RITMO &&
                ritmo_seguinte(10, 0, 150) == 10.5,
            "DVR: the pace has a minimum and a maximum, and a reading of zero does not make it run away");
}

// The H.264 of other encoders, put in the shape of the one that the goggles are known to take.
static void h264_selftest() {
    using namespace h264;
    // What NVENC gives at 100 fps in BT.709, which real goggles displayed.
    const Bytes sps = em_hex("67640033ac2b403c0113f2e02d40808050000003001000000c88f1c2aa"), pps = em_hex("68ee3cb0");
    confere(with_our_vui(sps.data(), sps.size(), 100, true) == sps, "H.264: the SPS of NVENC comes out the same, byte by byte");
    {
        // From x264: no VUI but the timing, and one with the HRD of a constant bitrate.
        const Bytes plain = em_hex("6764002aacb403c0113f2e0220000003002000000f01e30654"),
                    hrd = em_hex("6764002aacb403c0113f2e0220000003002000000f0d0c001e848003d09bd4501f1832a0"),
                    ours = em_hex("6764002aacb403c0113f2e02d4080815000003000100000300788f1c2aa0");
        confere(with_our_vui(plain.data(), plain.size(), 60, false) == ours && with_our_vui(hrd.data(), hrd.size(), 60, false) == ours,
                "H.264: the SPS of another encoder keeps what describes the video, and gets the VUI of the goggles");
    }
    {
        // With scaling matrices: a default one, an absent one and a whole one of 64.
        BitWriter w;
        w.bits(0x67640033, 32);
        for (const uint32_t v : {0u, 1u, 0u, 0u}) w.ue(v);
        w.bits(1, 2);
        for (int i = 0; i < 8; i++) {
            w.bits(i == 0 || i == 6, 1);
            if (i == 0) w.ue(16);  // -8: the next one would be zero
            for (int j = 0; i == 6 && j < 64; j++) w.ue(j % 2 ? 1 : 2);
        }
        for (const uint32_t v : {4u, 2u, 3u}) w.ue(v);
        w.bits(0, 1);
        for (const uint32_t v : {119u, 67u}) w.ue(v);
        w.bits(7, 3);
        for (const uint32_t v : {0u, 0u, 0u, 4u}) w.ue(v);
        w.bits(0, 1);
        const Bytes scaled = w.nal();
        SpsInfo s;
        const Bytes ours = with_our_vui(scaled.data(), scaled.size(), 100, true, &s);
        const Bytes cut(scaled.begin(), scaled.begin() + 12);
        confere(!ours.empty() && s.references == 3 && s.level == 51 && with_our_vui(ours.data(), ours.size(), 100, true) == ours &&
                    with_our_vui(cut.data(), cut.size(), 100, true).empty(),
                "H.264: an SPS with scaling matrices is understood, and one that ends midway is refused");
    }
    const Bytes start = {0, 0, 0, 1}, short_start = {0, 0, 1}, i_slice = {0x65, 0x88, 0x84, 0x21}, p_slice = {0x61, 0xe0, 0x22, 0x11},
                b_slice = {0x01, 0xa8, 0x22, 0x11}, sei = {6, 5, 1, 7, 0x80}, filler = {12, 0xff, 0x80}, zeros = {0, 0, 0};
    const Bytes whole = juntar({start, {9, 0x10}, start, sps, start, pps, start, i_slice});
    Bytes out;
    bool idr = false;
    {
        GogglesStream s(100, true);
        s.rewrite(juntar({short_start, sei, short_start, sps, short_start, pps, short_start, i_slice, zeros, short_start, filler, zeros}), out, idr);
        const bool first = out == whole && idr && s.has_parameters();
        s.rewrite(juntar({short_start, p_slice}), out, idr);
        confere(first && !idr && out == juntar({start, {9, 0x30}, start, p_slice}) && s.slices() == 1 && !s.reorders(),
                "H.264: a unit is left with the delimiter, the parameters before an IDR and the slices, and nothing else");
        s.rewrite(juntar({start, b_slice}), out, idr);
        confere(s.reorders(), "H.264: a B slice is noticed");
    }
    {
        GogglesStream s(100, true);
        s.rewrite(juntar({start, sps, start, pps}), out, idr);
        const bool nothing = out.empty() && !idr && s.has_parameters();
        s.rewrite(juntar({start, i_slice}), out, idr);
        confere(nothing && out == whole && idr, "H.264: parameters that come apart from the video go before each IDR");
    }
}

// The cases of the --selftest of dvr_deinterlace.py, from Visor-Mods/dvr-decoder.
static void autoteste_plano_do_dvr() {
    using namespace dvr;
    auto campo = [](uint32_t n, int linhas, uint32_t epoca = 1) { return std::optional<Marca>(Marca{(Linhas)linhas, Tipo::CAMPO, n, epoca}); };
    auto outra = [](int linhas, Tipo t, uint32_t n, uint32_t epoca = 1) { return std::optional<Marca>(Marca{(Linhas)linhas, t, n, epoca}); };
    auto seguidos = [&](const std::string& paridades) {
        Marcas m;
        for (char c : paridades) m.push_back(campo((uint32_t)m.size(), c - '0'));
        return m;
    };
    auto plano = [](const Marcas& m, std::vector<uint32_t> campos = {}, std::optional<Linhas> palpite = {}) {
        campos.resize(m.size(), 1);
        return planejar(m, campos, palpite);
    };
    auto alterna = [](const Plano& p) {
        for (size_t i = 1; i < p.periodos.size(); i++)
            if (p.periodos[i].linhas == p.periodos[i - 1].linhas) return false;
        return true;
    };
    // How many periods: in total, as they came, shifted and inserted.
    auto contas = [&](const Plano& p, size_t total, size_t como_veio, size_t deslocados, size_t inseridos) {
        return alterna(p) && p.periodos.size() == total && p.contar(Feito::COMO_VEIO) == como_veio &&
               p.contar(Feito::DESLOCADO) == deslocados && p.contar(Feito::INSERIDO) == inseridos;
    };
    const Plano cima = plano(seguidos("010101010")), baixo = plano(seguidos("101010101"));
    confere(contas(cima, 9, 9, 0, 0) && cima.primeiras() == DE_CIMA && contas(baixo, 9, 9, 0, 0) && baixo.primeiras() == DE_BAIXO,
            "DVR: a flawless recording goes as it came, whether it starts with the top or the bottom lines");
    {
        const Plano p = plano({campo(1, 0), campo(2, 1), outra(1, Tipo::REPETIDA, 2), campo(4, 1), campo(5, 0)});
        const Plano q = plano({campo(1, 0), campo(2, 1), outra(1, Tipo::REPETIDA, 2), outra(1, Tipo::REPETIDA, 2), campo(5, 0)});
        confere(contas(p, 5, 4, 1, 0) && p.periodos[2].feito == Feito::DESLOCADO && contas(q, 5, 4, 1, 0),
                "DVR: a repeat in place of a field of the other lines is shifted");
    }
    {
        const Plano p = plano({campo(1, 0), campo(2, 1), campo(6, 1), campo(7, 0)});
        const Plano q = plano({campo(1, 0), campo(2, 1), campo(5, 0), campo(6, 1)});
        const Plano r = plano({campo(1, 0), campo(2, 1), campo(0, 1, 2), campo(1, 0, 2)});
        confere(contas(p, 5, 4, 0, 1) && p.periodos[2].imagem == 2 && p.periodos[2].linhas == DE_CIMA &&
                    p.periodos[2].feito == Feito::INSERIDO && p.periodos[3].imagem == 2 && contas(q, 4, 4, 0, 0) && contas(r, 5, 4, 0, 1),
                "DVR: a cut that repeats the parity gets one period; one that does not, nothing");
    }
    {
        const Plano p = plano(seguidos("01010110001010101"));
        confere(contas(p, 18, 15, 2, 1) && p.periodos[9].imagem == 9 && p.periodos[9].feito == Feito::INSERIDO &&
                    contas(plano(seguidos("01010001010101")), 14, 13, 1, 0),
                "DVR: a parity that changes for good, with no cut, gets one period; a stray change is only shifted");
        confere(contas(plano(seguidos("011010")), 6, 2, 4, 0) && contas(plano(seguidos("0110101")), 8, 7, 0, 1),
                "DVR: a parity change only counts with four more fields");
    }
    {
        bool ok = true;
        for (size_t segurada = 2; segurada < 7; segurada++) {
            std::vector<uint32_t> campos(8, 1);
            campos[segurada] = 2;
            const Plano p = plano(seguidos("01101010"), campos);
            ok = ok && alterna(p) && p.periodos.size() == 9 && !p.contar(Feito::INSERIDO) && p.segurados == 1 &&
                 p.periodos[segurada + 1].feito == Feito::COMO_VEIO;
        }
        const Plano p = plano({campo(1, 0), campo(2, 1), campo(5, 0)}, {1, 3, 1});
        confere(ok && contas(p, 5, 4, 1, 0) && p.segurados == 2, "DVR: a picture that lasts more than one field restores the parity by itself");
    }
    {
        const auto preta = outra(2, Tipo::PRETA, 2);
        const Plano p = plano({campo(1, 1), preta, preta, {}, campo(5, 1)});
        const Plano q = plano(Marcas(6), {}, DE_BAIXO);
        confere(alterna(p) && p.primeiras() == DE_BAIXO && p.contar(Feito::PRETO) == 2 && p.sem_marca == 1 && p.periodos.size() == 5 &&
                    contas(q, 6, 6, 0, 0) && q.primeiras() == DE_BAIXO && q.sem_marca == 6,
                "DVR: black and unmarked pictures take whatever place there is; with no marks at all, alternates from the guess");
    }
    {
        const auto aviso = outra(2, Tipo::AVISO, 0, 0);
        const Plano p = plano({aviso, campo(7, 1), campo(8, 0)}, {60, 1, 1});
        confere(p.periodos.size() == 2 && p.primeiras() == DE_BAIXO && p.periodos[0].imagem == 1 && p.do_aviso == 1 && !p.segurados,
                "DVR: the notice at the start is left out, however long it lasts");
    }
}

static void autoteste_leitura_do_dvr() {
    using namespace dvr;
    const std::string cabeca = "4e010523a896e984e1f1d6e59b9c78c1a76d69af";
    auto unidade = [](const Bytes& b) { return Unidade{b.data(), b.size()}; };
    auto texto = [](const char* t) { return liveview::Bytes((const uint8_t*)t, (const uint8_t*)t + strlen(t)); };
    const Bytes marca = juntar({em_hex(cabeca), texto("11r0001a3f100000002"), {0x80}});
    const auto m = ler_marca(unidade(marca));
    Bytes versao = marca, dono = marca, numero = marca;
    versao[20] = '2';
    dono[5] = 0;
    numero[25] = 'g';
    confere(m && m->linhas == DE_BAIXO && m->tipo == Tipo::REPETIDA && m->campo == 0x1a3f1 && m->epoca == 2 && !ler_marca(unidade(versao)) &&
                !ler_marca(unidade(dono)) && !ler_marca(unidade(numero)) && !ler_marca({marca.data(), 38}),
            "DVR: the mark, as the recorder writes it, and none from another version, from another owner or cut");
    const Bytes amostra = juntar({{0, 0, 0, 40}, marca, em_hex("000000042601af10" "000000040201d011" "0000000402015011")});
    LeitorDeMarcas l(4), cortada(4);
    confere(marca.size() == 40 && l.amostra(amostra.data(), amostra.size()) && l.marcas.size() == 2 && l.marcas[0] && !l.marcas[1] &&
                !cortada.amostra(amostra.data(), amostra.size() - 1),
            "DVR: the mark belongs to the picture that starts after it, and a cut sample is refused");

    const Campos c(4, 4);
    auto linhas = [](std::initializer_list<int> v, size_t largura) {
        Bytes b;
        for (int x : v) b.insert(b.end(), largura, (uint8_t)x);
        return b;
    };
    const Bytes campo = juntar({linhas({10, 20, 30, 40}, 4), linhas({100, 120, 100, 120}, 2)});
    const Bytes baixo = c.deslocar(campo, DE_BAIXO);
    confere(baixo == juntar({linhas({15, 25, 35, 40}, 4), linhas({110, 120, 110, 120}, 2)}) &&
                c.deslocar(campo, DE_CIMA) == juntar({linhas({10, 15, 25, 35}, 4), linhas({100, 110, 100, 110}, 2)}) &&
                c.tecer(campo, baixo) == juntar({linhas({10, 15, 20, 25, 30, 35, 40, 40}, 4), linhas({100, 110, 120, 120, 100, 110, 120, 120}, 2)}),
            "DVR: a field is shifted by half a line, and two are woven into a frame");

    const Duracoes d = contar_campos({{0, 0, 1001}, {0, 0, 1001}, {0, 0, 3003}, {0, 0, 1001}, {0, 0, 0}});
    confere(d.passo == 1001 && d.campos == std::vector<uint32_t>{1, 1, 3, 1, 1}, "DVR: how many fields each picture lasts");
}

// The two Tinkerglass protocols, against the bytes protoc gives for the same messages of its contracts.
static void autoteste_do_tinkerglass() {
    using namespace tinkerglass;
    auto do_link = [](const char* h) { return ler_do_link(em_hex(h)); };
    auto do_pc_display = [](const char* h) {
        const Bytes b = em_hex(h);
        return ler_do_pc_display(b.data() + 4, b.size() - 4);
    };
    confere(pedido(7, PEDIDO_INICIAR, iniciar(PC_DISPLAY)) == em_hex("1218080712140a097063646973706c617912022d311801209875") &&
                pedido(8, PEDIDO_ABRIR_CANAL, abrir_canal(PC_DISPLAY, 4321)) == em_hex("12130808aa020e0a097063646973706c617910e121") &&
                pedido(9, PEDIDO_FECHAR_CANAL, Escritor().numero(1, 3)) == em_hex("12070809b202020803"),
            "Tinkerglass: the requests to start PC Display and to open and close the channel");
    {
        const DoLink b = do_link("0a0908021205302e352e30"), i = do_link("12090807220508e1211001"), a = do_link("12070808a201020803"),
                     e = do_link("120c080910031a066e6f20617070"), f = do_link("1a093a070803120366696d"), t = do_link("1a071a050a0366696d");
        confere(b.tipo == DoLink::BEM_VINDO && b.protocolo == 2 && b.texto == "0.5.0" && i.tipo == DoLink::RESPOSTA && i.resposta.id == 7 &&
                    i.resposta.codigo == Resposta::OK && i.resposta.processo == 4321 && a.resposta.id == 8 && a.resposta.canal == 3 &&
                    e.resposta.codigo == Resposta::SEM_O_APLICATIVO && e.resposta.texto == "no app" && f.tipo == DoLink::CANAL_FECHADO &&
                    f.canal == 3 && f.texto == "fim" && t.tipo == DoLink::ENCERRANDO && t.texto == "fim" && do_link("1a020a00").tipo == DoLink::OUTRA,
                "Tinkerglass: the link's replies and notices");
    }
    {
        const Bytes au = em_hex("0000000165");
        confere(configurar(1) == em_hex("000000060a01318a0400") && sinal(1000000) == em_hex("000000079a030408c0843d") &&
                    encerrar() == em_hex("00000005a203020802") &&
                    video(1000000, true, au.data(), au.size()) == em_hex("0000001092030d08c0843d180122050000000165"),
                "PC Display: the video and the requests, with the size in front");
    }
    {
        const DoPcDisplay i = do_pc_display("00000010da030d080410800f18b808200230ed02"), s = do_pc_display("0000000cca030908c0843d10c096b102"),
                          q = do_pc_display("0000001ad2031708c0843d10a89eb10218d0e4b102208c15280530013803");
        confere(i.tipo == DoPcDisplay::INFORMACAO && i.versao == 4 && i.largura == 1920 && i.altura == 1080 && i.decodificador == 2 &&
                    do_pc_display("000000060a0131920400").tipo == DoPcDisplay::CONFIGURADO && do_pc_display("000000060a0131920400").situacao == 0 &&
                    do_pc_display("000000080a01319204021003").situacao == 3 && s.tipo == DoPcDisplay::SINAL && s.pc_us == 1000000 &&
                    s.oculos_us == 5000000 && q.tipo == DoPcDisplay::QUADRO && q.pc_us == 1000000 && q.oculos_us == 5010000 &&
                    q.decodificar_us == 2700 && q.perdidos == 3 && do_pc_display("000000078202040a026f69").texto == "oi" &&
                    do_pc_display("000000138a02100d0000c03f15000000c0200528013003").tipo == DoPcDisplay::OUTRA,
                "PC Display: the introduction, the confirmation, the signal, the times of a frame, and the rest is ignored");
    }
    {
        const Bytes cortado = em_hex("1a056162"), grande = em_hex("0affffffffffffffffff01");
        Leitor a(cortado), b(grande);
        confere(!a.proximo() && !a.valido && !b.proximo() && !b.valido && !Leitor(cortado.data(), 0).proximo(), "Tinkerglass: a cut protobuf is refused");
    }
    {
        // Two frames, and one with an odd byte 3 between them, fed byte by byte; and the rest of an earlier conversation.
        const Bytes tudo = em_hex("540100000100000041" "540103010100000058" "5401030002000000" "4243");
        SeparadorDeQuadros s;
        std::vector<Quadro> v;
        Quadro q;
        for (uint8_t x : tudo) {
            s.alimentar(&x, 1);
            while (s.proximo(q)) v.push_back(q);
        }
        const bool juntou = v.size() == 2 && v[0].canal == 0 && v[0].conteudo == Bytes{'A'} && v[1].canal == 3 && v[1].conteudo == Bytes{'B', 'C'};
        const Bytes resto = em_hex("00112233445566778899");
        s.alimentar(resto.data(), resto.size());
        const bool largou = !s.proximo(q);
        s.alimentar(tudo.data(), 9);
        confere(juntou && largou && s.proximo(q) && q.conteudo == Bytes{'A'},
                "Tinkerglass: frames are put together from pieces, and the rest of an earlier conversation is dropped");
    }
    {
        SeparadorDeRegistros s(1000);
        std::vector<size_t> tamanhos;
        auto anotar = [&](const uint8_t*, size_t n) { tamanhos.push_back(n); };
        const bool ok = s.alimentar(em_hex("00000002aabb0000"), anotar) && s.alimentar(em_hex("0001cc"), anotar);
        confere(ok && tamanhos == std::vector<size_t>{2, 1} && !SeparadorDeRegistros(1000).alimentar(em_hex("00000000"), anotar) &&
                    !SeparadorDeRegistros(1000).alimentar(em_hex("56484f4c"), anotar),
                "PC Display: records are put together from pieces, and an impossible size is refused");
    }
    {
        // The goggles 4 s ahead: the slow signal, of 80 ms, is off by 30, and the one of 2 ms gets it right.
        tinkerglass::Diagnostico d;
        d.desde = 10;
        d.relogio.sinal(1000000, 5070000, 1080000);
        d.relogio.sinal(2000000, 6001000, 2002000);
        for (uint64_t k = 0; k < 100; k++) {
            DoPcDisplay q;
            q.pc_us = 3000000 + k * 10000;
            q.oculos_us = q.pc_us + 4000000 + (k < 90 ? 12000 : 20000);
            q.decodificar_us = 2700;
            q.perdidos = 2;
            d.quadro(q);
        }
        confere(d.texto(11, 1) == "100.0 fps on screen, decoded in 2.7 ms, from sending to screen 12.0 ms (95 % within 20.0), 3 frames lost" &&
                    d.texto(12, 0).empty(),
                "PC Display: the stats from the goggles, with their clock set by the fastest signal");
    }
    {
        const Bytes helo = pedir_o_liveview(0x01020304);
        confere(pedido(7, PEDIDO_INICIAR, iniciar(SCREEN_CAST)) == em_hex("1216080712120a0a73637265656e63617374180120b0ea01") &&
                    helo == em_hex("0000001848454c4f0000000501020304000000010000000000000000") && encerrar_o_screen_cast() == em_hex("0000000451554954"),
                "Screen Cast: the requests to open, to receive LiveView and to end");
        auto ler = [](const Bytes& b) { return ler_do_screen_cast(b.data(), b.size()); };
        const Bytes info = em_hex("494e464f0000000501020304000007800000043800000000" "00000001" "00000001"),
                    video = em_hex("4652414d00000000000f424000000007" "0000000165"), fim = em_hex("444f4e4566696d");
        Bytes medidas = em_hex("53544154");
        medidas.resize(56);
        medidas[27] = 9;
        const DoScreenCast i = ler(info), v = ler(video), m = ler(medidas), f = ler(fim);
        confere(i.tipo == DoScreenCast::INFORMACAO && i.versao == 5 && i.numero == 0x01020304 && v.tipo == DoScreenCast::VIDEO &&
                    Bytes(v.dados, v.dados + v.tamanho) == em_hex("0000000165") && m.tipo == DoScreenCast::MEDIDAS && m.largadas == 9 &&
                    f.tipo == DoScreenCast::FIM && f.texto == "fim",
                "Screen Cast: the introduction, the video, the stats and the end");
        medidas.pop_back();
        confere(ler(medidas).tipo == DoScreenCast::OUTRA && ler(Bytes(video.begin(), video.begin() + 16)).tipo == DoScreenCast::OUTRA &&
                    ler(em_hex("504f4e47")).tipo == DoScreenCast::OUTRA && ler(em_hex("4652")).tipo == DoScreenCast::OUTRA,
                "Screen Cast: a cut or unknown record is ignored");
    }
    {
        liveview::Origem o;
        const bool de_fabrica = o.tipo == liveview::Origem::TINKERGLASS && o.host.empty() && !o.na_rede_usb();
        const bool dji = o.ler("dji") && o.tipo == liveview::Origem::DJI && o.na_rede_usb();
        const bool prova = o.ler("dji@127.0.0.1:9003") && !o.na_rede_usb() && o.porta == 9003;
        const bool ruins = o.ler("visor") || o.ler("127.0.0.1:9003") || o.ler("dji@") || o.ler("tinkerglass@x") || o.ler("");
        confere(de_fabrica && dji && prova && !ruins && o.host == "127.0.0.1" && o.ler("tinkerglass") && o.host.empty(),
                "LiveView: the source is Tinkerglass, unless DJI is asked for");
    }
    {
        Destino d;
        const bool de_fabrica = d.tipo == Destino::TINKERGLASS && d.host.empty();
        const bool prova = d.ler("visor@127.0.0.1:9153") && d.tipo == Destino::VISOR && d.host == "127.0.0.1" && d.porta == 9153;
        const bool ruins = d.ler("127.0.0.1:9153") || d.ler("visor@") || d.ler("visor@x") || d.ler("visor@:1") || d.ler("tinkerglass@x:0") || d.ler("");
        confere(de_fabrica && prova && !ruins && d.tipo == Destino::VISOR && d.ler("tinkerglass") && d.tipo == Destino::TINKERGLASS && d.host.empty(),
                "VTX: the target is Tinkerglass, unless Visor is asked for");
    }
    {
        Destino d;
        const bool goggles3 = !d.over_network() && d.frame_rates().size() == 4 && d.frame_rates().best == 100 && std::string(d.id()) == "tinkerglass";
        const bool n3 = d.ler("tinkerglass-n3") && d.tipo == Destino::TINKERGLASS_N3 && d.over_network() &&
                        std::vector<int>(d.frame_rates().begin(), d.frame_rates().end()) == std::vector<int>{60, 120} &&
                        d.frame_rates().best == 120 && std::string(d.id()) == "tinkerglass-n3";
        const bool prova = d.ler("tinkerglass-n3@127.0.0.1:9153") && d.host == "127.0.0.1" && d.porta == 9153;
        const bool ruins = d.ler("n3") || d.ler("tinkerglass-n") || d.ler("tinkerglass-n3@");
        const bool visor = d.ler("visor") && d.over_network() && d.frame_rates().best == 100 && std::string(d.id()) == "visor";
        confere(goggles3 && n3 && prova && !ruins && visor, "VTX: the Goggles N3 is a target of its own, over the network, at 120 or 60 fps");
    }
}

// The values a text takes, in the order formatar reads them: "%s, %.1f" and "%2$.1f: %1$s" give "s f".
static std::string valores(const char* t) {
    std::map<int, std::string> tipos;
    int n = 0, com_lugar = 0;
    while ((t = strchr(t, '%')) != nullptr) {
        if (*++t == '%') {
            t++;
            continue;
        }
        const size_t d = strspn(t, "0123456789");
        const bool lugar = d && t[d] == '$';
        const int qual = lugar ? atoi(t) : n + 1;
        if (lugar) t += d + 1;
        t += strspn(t, "-+ #0123456789.*");
        const size_t tamanho = strspn(t, "hljzt");
        if (!isalpha((unsigned char)t[tamanho])) continue;  // a stray %, from a text that does not go through formatar
        n++;
        com_lugar += lugar;
        tipos[qual] = std::string(t, tamanho + 1);
    }
    if (com_lugar && com_lugar != n) return "misturados";
    std::string r;
    for (const auto& [qual, tipo] : tipos) r += (r.empty() ? "" : " ") + tipo;
    return r;
}

static void autoteste_do_idioma() {
    using namespace idioma;
    auto formas = [](const wchar_t* lingua, std::initializer_list<unsigned long long> numeros) {
        std::string r;
        for (unsigned long long n : numeros) r += std::to_string(LINGUAS[achar(lingua)].plural(n));
        return r;
    };
    confere(formas(L"en", {0, 1, 2}) == "101" && formas(L"pt-BR", {0, 1, 2}) == "001",
            "language: the plural of English, and that of Portuguese, where 0 is singular");
    confere(formas(L"pl", {1}) == "0" && formas(L"pl", {2, 3, 4, 22}) == "1111" && formas(L"pl", {0, 5, 12, 21, 112}) == "22222",
            "language: the three forms of Polish");
    confere(formatar("%2$s: %1$d", 7, "a") == "a: 7" && formatar("%s: %d", "a", 7) == "a: 7",
            "language: a translation can change the order of the values");
    confere(achar(L"pt-PT") >= 0 && achar(L"pt-PT") == achar(L"pt-BR") && achar(L"PL_pl") == achar(L"pl") && achar(L"xx") < 0 && achar(L"") < 0,
            "language: pt-PT gives pt-BR, and one that does not exist gives none");
    confere(valores("%s %5.1f %% %llu") == "s f llu" && valores("%3$llu %1$s %2$.1f") == "s f llu" && valores("%1$s %s") == "misturados" &&
                valores("%s") != valores("%d") && valores("100 %").empty(),
            "language: the values of a text, in the order it takes them");
    std::string trocadas;
    for (const Lingua& l : LINGUAS) {
        for (size_t i = 0; i < l.quantas; i++) {
            const Traducao& t = l.tabela[i];
            const char* contexto = strchr(t.chave, '\004');
            const std::string em_ingles = valores(contexto ? contexto + 1 : t.chave);
            for (const char* texto : t.textos)
                if (texto && valores(texto) != em_ingles) trocadas += std::string("\n         ") + l.codigo + ": " + texto;
        }
    }
    confere(trocadas.empty(), ("language: every translation takes the same values as the English text" + trocadas).c_str());
}

// In English, with the fixed phrases: it is for developers, and checks texts that the engine translates.
static int autoteste() {
    idioma::usar(L"en");
    autoteste_do_idioma();

    uint8_t c[16];
    cumprimento(c, 60, false);
    const uint8_t esperado[16] = {0x56, 0x4d, 0x53, 0x32, 0x80, 0x07, 0, 0, 0x38, 0x04, 0, 0, 0x3c, 0, 0, 0};
    confere(memcmp(c, esperado, 16) == 0, "handshake at 60 fps, the same as VisorSim's, read on 2026-12-07");
    cumprimento(c, 100, true);
    confere(memcmp(c, "VMS3", 4) == 0 && c[12] == 100, "diagnostics handshake: VMS3 and 100 fps");

    Diagnostico d;
    confere(d.linha("VSCAN 1000 100 !") && d.linha("VHUD 1000 0 0 0 0 !") && d.texto.empty(),
            "diagnostics: the first VHUD only stores the counters");
    confere(d.linha("VSCAN 2000 200 !") && d.linha("VHUD 2000 100 2500000 99 3 !") &&
                d.texto == "RX 100.0 fps   20.0 Mb/s   Plane 99.0 fps   Scanout 100.0 Hz   Drops 3.0/s",
            "diagnostics: the rates between two VHUD, like VisorSim");
    confere(d.linha("VHUD 3000 200 5000000 -1 3 !") && d.texto.find("Plane -- fps   Scanout -- Hz") != std::string::npos,
            "diagnostics: a missing counter, and a VHUD without a VSCAN from the same instant, give --");
    confere(d.linha("VHUD OFF !") && d.hud_desligado, "diagnostics: VHUD OFF");
    confere(!d.linha("VHUD 1 2 3 !") && !d.linha("VSCAN 5 6 7 !") && !d.linha("lixo"), "diagnostics: a line in the wrong format");

    confere(divisor_vblank(240, 120) == 2 && divisor_vblank(240, 60) == 4 && divisor_vblank(200, 100) == 2 &&
                divisor_vblank(100, 100) == 1 && divisor_vblank(240, 100) == 0 && divisor_vblank(0, 100) == 0,
            "clock: vblank only when the screen is a multiple of the sending rate");
    int64_t pulados = -1;
    const int64_t k1 = tique_seguinte(0, 0.01, 5, 0.0549, pulados);
    const bool sem_pular = k1 == 5 && pulados == 0;
    const int64_t k2 = tique_seguinte(0, 0.01, 5, 0.0831, pulados);
    confere(sem_pular && k2 == 9 && pulados == 4, "clock: a tick late by more than one period moves along the grid and counts the skipped ones");

    confere(igual(encaixe(1920, 1080), {0, 0, 1920, 1080}), "fit: 1920 × 1080 fills the frame");
    confere(igual(encaixe(1280, 720), {320, 180, 1600, 900}), "fit: a smaller window goes whole, centered, without enlarging");
    confere(igual(encaixe(801, 601), {558, 238, 1359, 839}), "fit: an odd size, with the corner on an even pixel");
    confere(igual(encaixe(3840, 2160), {0, 0, 1920, 1080}), "fit: 4K reduced to 1920 × 1080");
    confere(igual(encaixe(2560, 1080), {0, 134, 1920, 944}), "fit: 21:9 reduced by the width, black above and below");
    confere(igual(encaixe(1920, 1200), {96, 0, 1824, 1080}), "fit: 16:10 reduced by the height, black on the sides");
    confere(igual(encaixe(800, 2000), {744, 0, 1176, 1080}), "fit: a tall window reduced by the height");
    confere(igual(encaixe(1920, 800), {0, 140, 1920, 940}), "fit: only the height smaller, without reducing");
    confere(descrever_encaixe(1280, 720) == "1280 × 720: full size, centered, with black all around" &&
                descrever_encaixe(2560, 1080) == "2560 × 1080: scaled down to 1920 × 810, centered, with black above and below",
            "fit: the text the app shows");

    {
        DXGI_OUTDUPL_POINTER_SHAPE_INFO i = {};
        i.Type = DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME;
        i.Width = 4;
        i.Height = 2;  // the AND mask on top of the XOR one, one line each
        i.Pitch = 4;
        // Pixel 0 in the highest bit: AND 0011 and XOR 0101.
        const FormaCursor mono = converter_cursor(i, {0x30, 0, 0, 0, 0x50, 0, 0, 0});
        confere(mono.largura == 4 && mono.altura == 1 && mono.cor == std::vector<uint32_t>{0xff000000, 0xffffffff, 0, 0} &&
                    mono.inverter == std::vector<uint32_t>{0, 0, 0, 0xffffffff},
                "monochrome pointer: AND 0 gives black with XOR 0 and white with XOR 1; AND 1 keeps the screen with XOR 0 and "
                "inverts it with XOR 1");
        confere(converter_cursor(i, {0x30, 0, 0, 0}).largura == 0, "pointer: a shape shorter than its stated size comes out empty");
        i.Type = DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR;
        i.Width = 2;
        i.Height = 1;
        i.Pitch = 8;
        const FormaCursor cor = converter_cursor(i, {200, 100, 50, 128, 1, 2, 3, 255});  // B, G, R and A
        confere(cor.largura == 2 && cor.altura == 1 && cor.cor == std::vector<uint32_t>{0x80193264, 0xff030201} &&
                    cor.inverter.empty(),
                "color pointer: premultiplied alpha, and nothing inverted");
        i.Type = DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR;
        i.Width = 3;
        i.Pitch = 12;
        const FormaCursor m = converter_cursor(i, {30, 20, 10, 0, 0, 0, 0, 0xff, 0xff, 0xff, 0xff, 0xff});
        confere(m.largura == 3 && m.cor == std::vector<uint32_t>{0xff0a141e, 0, 0} &&
                    m.inverter == std::vector<uint32_t>{0, 0, 0xffffffff},
                "masked color pointer: alpha 0 gives the opaque color; alpha 0xFF keeps the screen with black and inverts it with any other color");
    }
    {
        const NoQuadro k4 = mapear_no_quadro(3840, 2160, 1000, 600);
        confere(k4.x == 500 && k4.y == 300 && k4.escala_x == 0.5 && k4.escala_y == 0.5,
                "pointer: on a 4K screen, reduced, it goes to half the position and half the size");
        const NoQuadro menor = mapear_no_quadro(1280, 720, 100, 50);
        confere(menor.x == 420 && menor.y == 230 && menor.escala_x == 1 && menor.escala_y == 1,
                "pointer: on a 1280 × 720 picture, centered, it moves with the picture's corner");
        const NoQuadro fhd = mapear_no_quadro(1920, 1080, 123, 456);
        confere(fhd.x == 123 && fhd.y == 456 && fhd.escala_x == 1 && fhd.escala_y == 1, "pointer: on a Full HD screen, 1:1");
    }
    confere(texto_medidas(99.6, 24.08) == "100 fps\n24 Mbps" && texto_medidas(60, 16) == "60 fps\n16 Mbps" &&
                texto_medidas(120, 31.7) == "120 fps\n32 Mbps",
            "stats on the goggles: the frames per second and, below, the bitrate, short and in whole numbers");
    {
        uint32_t cor = 0;
        const bool boas = ler_cor("ffcc00", cor) && cor == 0xffcc00 && ler_cor("#00FF7f", cor) && cor == 0x00ff7f;
        const bool ruins = ler_cor("fffff", cor) || ler_cor("1234567", cor) || ler_cor("gg0000", cor) || ler_cor("", cor) ||
                           ler_cor("#", cor) || ler_cor("ff cc0", cor);
        confere(boas && !ruins, "stats color: RRGGBB in hexadecimal, with or without the #, and nothing else");
    }

    confere(taxa_indicada(50) == 12 && taxa_indicada(60) == 16 && taxa_indicada(100) == 24 && taxa_indicada(120) == 30,
            "bitrates: the recommended one for each fps, with the 16 at 60 and the 24 at 100 of the VisorSim presets");
    confere(quadros_indicados(10) == 50 && quadros_indicados(16) == 60 && quadros_indicados(20) == 60 &&
                quadros_indicados(24) == 100 && quadros_indicados(50) == 100,
            "bitrates: the best fps for each bitrate, up to 100");
    {
        Par p = Par::de(60, 16).com_quadros(100);
        const bool puxou = p.mbps == 24;
        p = p.com_taxa(20).com_taxa(16);
        const bool fino = p.fps == 100 && p.mbps == 16;
        p = p.com_quadros(60);
        confere(puxou && fino && p.fps == 60 && p.mbps == 16,
                "bitrates: the fps pull the bitrate, and lowering it afterwards does not change the fps");
    }
    {
        Par p = Par::de(60, 16).com_taxa(32);
        const bool puxou = p.fps == 100;
        p = p.com_quadros(60);
        const bool fino = p.fps == 60 && p.mbps == 32;
        p = p.com_quadros(120);
        const bool cobre = p.mbps == 32;
        p = p.com_taxa(16);
        confere(puxou && fino && cobre && p.fps == 60 && p.mbps == 16,
                "bitrates: the bitrate pulls the fps, and changing them afterwards keeps a bitrate that is enough for them");
    }
    {
        Par p = Par::de(60, 32).com_quadros(100);
        const bool guardou = p.mbps == 32 && p.guia == Par::TAXA;
        p = Par::de(60, 20).com_quadros(100);
        confere(guardou && p.mbps == 24 && p.guia == Par::QUADROS,
                "bitrates: a saved pair above the recommended one is a choice of bitrate; below what the new fps need, it goes up");
    }
    {
        Par p = Par::de(100, 24).com_quadros(120);
        const bool puxou = p.mbps == 30;
        p = p.com_taxa(40);
        const bool manteve = p.fps == 120;
        p = p.com_taxa(24);
        confere(puxou && manteve && p.fps == 100, "bitrates: the bitrate does not take 120 fps away while it is enough for them");
    }
    {
        Par p = Par::de(120, 30, GOGGLES_N3_RATES).com_quadros(60);
        const bool sixty = p.fps == 60 && p.mbps == 16;
        p = p.com_taxa(24);
        const bool kept = p.fps == 60 && p.mbps == 24;
        p = p.com_taxa(30);
        confere(sixty && kept && p.fps == 120 && p.mbps == 30 && quadros_indicados(10, GOGGLES_N3_RATES) == 60 &&
                    quadros_indicados(24, GOGGLES_N3_RATES) == 60 && quadros_indicados(50, GOGGLES_N3_RATES) == 120,
                "bitrates: on the Goggles N3, they lead to 60 or 120 fps, and never to 50 or 100");
    }

    {
        using E = EnderecoIPv4;
        const AdaptadorIPv4 lan = {L"Ethernet", 12, false, false, {{"192.168.1.10", 24}}};
        auto oculos = [](bool dhcp, std::vector<EnderecoIPv4> es) { return AdaptadorIPv4{L"Ethernet 2", 20, true, dhcp, es}; };
        RedeUsb r = avaliar_rede_usb({lan});
        confere(r.estado == RedeUsb::SEM_OCULOS && !r.configurada && !r.pode_configurar(), "USB network: without the goggles adapter");
        r = avaliar_rede_usb({lan, oculos(false, {{"192.168.60.1", 30}})});
        confere(r.estado == RedeUsb::PRONTA && r.configurada && r.indice == 20 && !r.pode_configurar() &&
                    r.texto == "Goggles USB network ready: Ethernet 2 at 192.168.60.1/30",
                "USB network: a fixed 192.168.60.1/30 is ready, and can be undone");
        r = avaliar_rede_usb({lan, oculos(false, {{"192.168.60.1", 30, E::CONFERINDO}})});
        confere(r.estado == RedeUsb::CONFERINDO && r.configurada, "USB network: the address just set, which Windows is checking");
        r = avaliar_rede_usb({lan, oculos(true, {{"169.254.12.34", 16, E::CONFERINDO}})});
        confere(r.estado == RedeUsb::A_CONFIGURAR && !r.configurada && r.pode_configurar() &&
                    r.texto == "Goggles USB network needs setup: Ethernet 2 is on automatic, not at 192.168.60.1/30",
                "USB network: on automatic, with only the link-local address, to be set up");
        r = avaliar_rede_usb({lan, oculos(false, {{"192.168.60.1", 24}})});
        confere(r.estado == RedeUsb::A_CONFIGURAR && !r.configurada &&
                    r.texto == "Goggles USB network needs setup: Ethernet 2 is at 192.168.60.1/24, not at 192.168.60.1/30",
                "USB network: VisorSim's /24, to be set up");
        r = avaliar_rede_usb({{L"Ethernet", 12, false, false, {{"192.168.60.50", 24}}}, oculos(false, {{"192.168.60.1", 30}})});
        confere(r.estado == RedeUsb::PRONTA, "USB network: another network on 192.168.60.0/24 does not get in the way of the /30");
        r = avaliar_rede_usb({{L"Wi-Fi", 7, false, false, {{"192.168.60.2", 24}}}, oculos(false, {{"192.168.60.1", 30}})});
        const bool outro = r.estado == RedeUsb::CONFLITO && r.configurada && !r.pode_configurar();
        r = avaliar_rede_usb({{L"Wi-Fi", 7, false, false, {{"192.168.60.1", 24}}}, oculos(true, {})});
        const bool antes = r.estado == RedeUsb::CONFLITO && !r.configurada && !r.pode_configurar();
        r = avaliar_rede_usb({lan, oculos(false, {{"192.168.60.1", 30, E::DUPLICADO}})});
        confere(outro && antes && r.estado == RedeUsb::CONFLITO && r.configurada,
                "USB network: 192.168.60.1 or .2 on another adapter, or duplicated on the cable, is a conflict, which is not set up");
        r = avaliar_rede_usb({lan, oculos(false, {{"10.0.0.3", 24}})});
        const bool fixado = r.estado == RedeUsb::CONFLITO && !r.configurada && !r.pode_configurar() &&
                            r.texto.find("10.0.0.3/24 on Ethernet 2") != std::string::npos;
        r = avaliar_rede_usb({lan, oculos(true, {{"10.0.0.3", 24}})});
        confere(fixado && r.pode_configurar(),
                "USB network: someone else's fixed address is left alone; one that came from automatic is replaced");
        r = avaliar_rede_usb({lan}, {true, 10});
        const bool problema = r.estado == RedeUsb::SEM_REDE && !r.pode_configurar() && r.texto.find("code 10") != std::string::npos;
        r = avaliar_rede_usb({lan}, {true, 0});
        confere(problema && r.estado == RedeUsb::SEM_REDE && !r.pode_configurar(),
                "USB network: goggles on USB that Windows did not start, with the code, or whose network has not shown up yet");
    }

    h264_selftest();
    autoteste_do_tinkerglass();
    autoteste_liveview();
    autoteste_plano_do_dvr();
    autoteste_leitura_do_dvr();
    autoteste_saida_do_dvr();
    autoteste_consumo_do_dvr();

    escrever(g_falhas ? "\nSELFTEST_FAILED\n" : "\nSELFTEST_OK\n");
    return g_falhas ? 1 : 0;
}

struct Opcao {
    const char *nome, *valor, *descricao;
};

static constexpr Opcao COMANDOS[] = {
    // i18n: the command-line help; what a person types, such as send, --fps and nvidia, stays as it is
    {"list", "", N_("the screens on graphics card 0 and the windows")},
    {"power", "[on|off]", N_("the graphics card power profile for Goggles Utils")},
    {"network", "[setup|undo]", N_("192.168.60.1/30 on the goggles USB adapter, through the Windows permission prompt (UAC)")},
    {"liveview", N_("[options]"), N_("receives what the goggles show")},
    {"send", N_("[options]"), N_("VTX: sends the screen or the window to the goggles")},
    // i18n: placeholders: the file to convert and, optional, the file to write
    {"dvr", N_("RECORDING [OUTPUT] [options]"),
     N_("converts a recording from the Visor analog DVR, VISR_0001_UNPROCESSED.mp4 into VISR_0001.mp4, next to it")},
    {"--selftest", "", N_("for developers: checks the program itself, without the goggles")},
    {"--version", "", N_("the version")},
    {"--help, -h", "", N_("this help")},
};

static constexpr Opcao DO_LIVEVIEW[] = {
    // i18n: placeholder: the name of a file
    {"--record", N_("FILE"), N_("saves the video to an MP4 as it came, without recompressing")},
    {"--record-after", "S", N_("starts recording S seconds later")},
    {"--output", N_("FILE"), N_("saves the H.264 as it came")},
    {"--no-image", "", N_("only receives, without decoding")},
    {"--source", "F", N_("tinkerglass (the default), through Screen Cast, or dji, through the USB network; add @H:P for test goggles")},
    {"--seconds", "S", N_("stops after S seconds")},
};

static constexpr Opcao O_QUE_MANDAR[] = {
    {"--monitor", "N", N_("monitor on graphics card 0, as numbered by list")},
    // i18n: placeholder: a piece of text; the description repeats it
    {"--window", N_("TEXT"), N_("the window whose title contains TEXT, or whose program is TEXT")},
    {"--pattern", "", N_("a moving bar, to see the pacing on the goggles")},
};

static constexpr Opcao DO_SEND[] = {
    {"--with-frame", "", N_("the window with its title bar and borders")},
    {"--no-pointer", "", N_("without the mouse pointer on the goggles")},
    {"--stats", "", N_("the frames per second and, below, the bitrate, in the corner of the goggles, every 5 s")},
    {"--stats-size", "N", N_("their size, in frame pixels, from 12 to 120 (28)")},  // i18n: of the stats on the goggles
    {"--stats-color", "RRGGBB", N_("their color, in hexadecimal (ffffff, white)")},
    {"--fps", "N", N_("frames per second (100, or 120 with tinkerglass-n3)")},
    {"--mbps", "X", N_("H.264 bitrate, in Mb/s (the recommended one for --fps: 12 at 50, 16 at 60, 24 at 100, 30 at 120)")},
    {"--target", "D", N_("tinkerglass (the default), tinkerglass-n3 (the Goggles N3) or visor; add @H:P for a test receiver")},
    {"--encoder", "C", N_("nvidia or windows, the experimental one, for any card (nvidia, if graphics card 0 is one)")},
    {"--seconds", "S", N_("stops after S seconds")},
    {"--clock", "R", N_("auto, vblank or timer (auto: vblank if the monitor is a multiple of --fps)")},
    {"--output", N_("FILE"), N_("saves the H.264 that was sent")},
    {"--log", N_("FILE"), N_("saves the times of each frame to a CSV")},
    {"--no-diagnostics", "", N_("with Visor, uses the VMS2 handshake, without asking for the diagnostic lines")},
};

static constexpr Opcao DO_DVR[] = {
    {"--image", "I", N_("enhanced (the default), ai (enhanced, at twice the size) or original, like Visor's")},
    {"--quality", "N", N_("0 lossless, 1 high (the default), 2 balanced, 3 medium, 4 smallest")},
    {"--mbps", "X", N_("video bitrate, in Mb/s, instead of the quality")},
    {"--max-size", "MB", N_("limits the file to that many MB, of one million bytes")},
    {"--encoder", "C", N_("nvidia or windows (NVIDIA's, if there is one)")},
    {"--watts", "N",
     N_("the most the NVIDIA card can draw (250); with it, the two ffmpeg processes together get at most a quarter of the processor; "
        "0 removes both limits")},
    {"--marks", "", N_("only reports what the file says about its pictures")},
};

// The label in the margin, and the text from the column on, broken between words at 100 columns. A label that goes past
// the column stays alone on its line. Counts in UTF-16, in which an accented letter is a single one.
static std::string em_colunas(const std::string& rotulo, size_t coluna, const std::string& texto) {
    std::wstring antes, linha = larga(rotulo);
    if (!linha.empty() && linha.size() + 2 > coluna) antes = linha + L'\n', linha.clear();
    linha.resize(coluna, L' ');
    const std::wstring t = larga(texto);
    for (size_t i = 0, fim; i < t.size(); i = fim + 1) {
        fim = std::min(t.find(L' ', i), t.size());
        const bool primeira = linha.size() == coluna;
        if (!primeira && linha.size() + 1 + fim - i > 100) {
            antes += linha + L'\n';
            linha.assign(coluna, L' ');
        } else if (!primeira) {
            linha += L' ';
        }
        linha.append(t, i, fim - i);
    }
    return utf8(antes + linha) + "\n";
}

// One below the other, with the descriptions in the same column.
template <size_t N>
static void escrever_opcoes(const char* programa, const Opcao (&opcoes)[N]) {
    std::string rotulos[N];
    size_t coluna = 0;
    for (size_t i = 0; i < N; i++) {
        rotulos[i] = std::string("  ") + programa + opcoes[i].nome + (*opcoes[i].valor ? " " : "") + tr(opcoes[i].valor);
        // One that is too long, dvr's, does not widen the column of the others.
        if (const size_t n = larga(rotulos[i]).size() + 2; n < 45) coluna = std::max(coluna, n);
    }
    for (size_t i = 0; i < N; i++) escrever("%s", em_colunas(rotulos[i], coluna, tr(opcoes[i].descricao)).c_str());
}

static std::string linguas() {
    std::string r;
    for (const idioma::Lingua& l : idioma::LINGUAS) r += (r.empty() ? "" : ", ") + std::string(l.codigo);
    return r;
}

static void uso() {
    auto paragrafo = [](const std::string& t) { escrever("%s", em_colunas("", 0, t).c_str()); };
    paragrafo(formatar(tr("goggles-utils-cli %s: receives LiveView from the Goggles 3, and sends a screen or a window from the PC "
                          "to them or to the Goggles N3"), VERSION));
    escrever("\n");
    escrever_opcoes("goggles-utils-cli ", COMANDOS);
    escrever("\n%s\n", tr("with any command:"));
    escrever("%s", em_colunas("  --lang XX", 13, formatar(tr("the language of this run: %s"), linguas().c_str())).c_str());
    escrever("\n%s\n", tr("liveview options:"));
    escrever_opcoes("", DO_LIVEVIEW);
    escrever("\n%s\n", tr("what send transmits (one of the three; with none, monitor 0):"));
    escrever_opcoes("", O_QUE_MANDAR);
    escrever("\n%s\n", tr("send options:"));
    escrever_opcoes("", DO_SEND);
    escrever("\n%s\n", tr("dvr options:"));
    escrever_opcoes("", DO_DVR);
    escrever("\n");
    paragrafo(tr("Before liveview: with Tinkerglass, just connect the goggles over USB, and Screen Cast opens by itself; with DJI, set up the "
                 "network and, on the goggles, push the 5D button back and turn on Share Liveview to Mobile Device via Wi-Fi."));
    paragrafo(tr("Before send: with Tinkerglass, just connect the goggles over USB, and PC Display opens by itself; with tinkerglass-n3, "
                 "open Mods > PC Sim N3 > Open on them and set up the network; with Visor, open More > PC Sim on them, set up the network, and "
                 "stop VisorSim."));
    escrever("\n");
    paragrafo(tr("The former Portuguese names of the commands and options still work."));
}

// --lang, wherever it is, is taken out of argv. Without it, the language is the window's or the Windows one.
static bool escolher_a_lingua(int& argc, char** argv) {
    int ficam = 1;
    for (int i = 1; i < argc; i++) {
        if (nome_de_agora(argv[i]) != "--lang") {
            argv[ficam++] = argv[i];
            continue;
        }
        if (i + 1 >= argc) {
            escrever("%s\n", formatar(tr("missing value for %s"), argv[i]).c_str());
            return false;
        }
        if (!idioma::usar(larga(argv[++i]))) {
            escrever("%s\n", formatar(tr("there is no language %s; the available ones are: %s"), argv[i], linguas().c_str()).c_str());
            return false;
        }
    }
    argc = std::min(argc, ficam);
    return true;
}

static bool achar_janela(const std::string& texto, Fonte& f) {
    const std::wstring t = minusculas(larga(texto));
    for (const JanelaVisivel& j : listar_janelas(f.so_conteudo)) {
        if (minusculas(j.programa) == t || minusculas(j.titulo).find(t) != std::wstring::npos) {
            f.janela = j.h;
            return true;
        }
    }
    return false;
}

// Receives LiveView until Ctrl+C or the time limit. Exits with 0 if video came and the files were left whole.
static int receber_liveview(int argc, char** argv) {
    liveview::Sessao s;
    std::string gravar;
    double gravar_apos = 0;
    for (int i = 2; i < argc; i++) {
        const std::string a = nome_de_agora(argv[i]);
        auto valor = [&]() -> std::string {
            if (i + 1 >= argc) {
                escrever("%s\n", formatar(tr("missing value for %s"), argv[i]).c_str());
                exit(2);
            }
            return argv[++i];
        };
        if (a == "--record") gravar = valor();
        else if (a == "--record-after") gravar_apos = atof(valor().c_str());
        else if (a == "--output") s.o.arquivo = valor();
        else if (a == "--no-image") s.o.decodificar = false;
        else if (a == "--seconds") s.o.segundos = atof(valor().c_str());
        else if (a == "--source") {
            if (!s.o.origem.ler(valor())) {
                escrever("%s\n", tr("the source is tinkerglass or dji; add @HOST:PORT for a test receiver"));
                return 2;
            }
        } else {
            escrever("%s\n\n", formatar(tr("unknown option: %s"), argv[i]).c_str());
            uso();
            return 2;
        }
    }
    bool houve_video = false, gravou_mal = false;
    s.avisar = [&](liveview::Evento e, const std::string& t) {
        if (e == liveview::Evento::AO_VIVO) houve_video = true;
        escrever("%s\n", t.c_str());
    };
    s.medir = [](const liveview::Medidas& m) {
        // i18n: the stats of each second, on one line: video units, bitrate, pictures, size | units lost, units that missed the decoder
        escrever("%s\n", formatar(tr("[%4.0f s] %.1f units/s, %.1f Mb/s, %.1f pictures/s, %d × %d | %llu lost, %llu left out of the decoder"), m.t,
                                  m.unidades, m.mbps, m.imagens, m.tamanho.largura, m.tamanho.altura, (unsigned long long)m.perdidas,
                                  (unsigned long long)m.atrasadas).c_str());
    };
    s.ao_gravar = [&](const liveview::Gravado& g) {
        gravou_mal = !g.erro.empty();
        // i18n: the file, the video units saved, the units lost and, in the second one, the error
        escrever("%s\n", formatar(g.erro.empty() ? tr("recording: %s, %llu units, %llu lost") : tr("recording: %s, %llu units, %llu lost: %s"),
                                  g.caminho.c_str(), (unsigned long long)g.unidades, (unsigned long long)g.perdidas, g.erro.c_str()).c_str());
    };
    g_parar = &s.parar;
    std::atomic<bool> acabou{false};
    std::thread gravacao([&] {
        if (gravar.empty()) return;
        for (const double ate = agora() + gravar_apos; agora() < ate && !acabou;) Sleep(10);
        std::string erro;
        if (!acabou && !s.gravar(gravar, erro)) {
            gravou_mal = true;
            escrever("%s\n", erro.c_str());
        }
    });
    const int r = s.rodar();
    acabou = true;
    gravacao.join();
    s.parar_gravacao();
    g_parar = nullptr;
    return r ? r : houve_video && !gravou_mal ? 0 : 1;
}

static std::wstring caminho_inteiro(const std::string& c) {
    wchar_t inteiro[32768] = {};
    return GetFullPathNameW(larga(c).c_str(), (DWORD)std::size(inteiro), inteiro, nullptr) ? inteiro : larga(c);
}

// Converts a recording from the analog DVR. Exits with 0 if the file was left whole.
static int converter_dvr(int argc, char** argv) {
    dvr::Conversao c;
    std::vector<std::string> arquivos;
    std::string codificador, imagem = "enhanced";
    bool so_marcas = false;
    for (int i = 2; i < argc; i++) {
        const std::string a = nome_de_agora(argv[i]);
        auto valor = [&]() -> std::string {
            if (i + 1 >= argc) {
                escrever("%s\n", formatar(tr("missing value for %s"), argv[i]).c_str());
                exit(2);
            }
            return argv[++i];
        };
        if (a == "--marks") so_marcas = true;
        else if (a == "--image") imagem = nome_de_agora(valor());
        else if (a == "--quality") c.o.qualidade = atoi(valor().c_str());
        else if (a == "--mbps") c.o.kbps = (int)std::lround(atof(valor().c_str()) * 1000);
        else if (a == "--max-size") c.o.maximo = (uint64_t)(atof(valor().c_str()) * 1e6);
        else if (a == "--watts") c.o.watts = atoi(valor().c_str());
        else if (a == "--encoder") codificador = valor();
        else if (a.rfind("--", 0) != 0) arquivos.push_back(argv[i]);
        else {
            escrever("%s\n\n", formatar(tr("unknown option: %s"), argv[i]).c_str());
            uso();
            return 2;
        }
    }
    if (arquivos.empty() || arquivos.size() > 2 || c.o.qualidade < 0 || c.o.qualidade >= (int)std::size(dvr::QUALIDADES) || c.o.kbps < 0 || c.o.watts < 0 ||
        (!codificador.empty() && codificador != "nvidia" && codificador != "windows") || (imagem != "enhanced" && imagem != "ai" && imagem != "original")) {
        uso();
        return 2;
    }
    c.o.imagem = imagem == "ai" ? dvr::Imagem::COM_IA : imagem == "original" ? dvr::Imagem::ORIGINAL : dvr::Imagem::MELHORADA;
    const std::wstring entrada = caminho_inteiro(arquivos[0]);
    c.avisar = [](const std::string& t) { escrever("%s\n", t.c_str()); };
    if (so_marcas) {
        try {
            escrever("%s\n", c.examinar(entrada).c_str());
            return 0;
        } catch (const dvr::Erro& e) {
            escrever("%s\n", e.what());
            return 1;
        }
    }
    const std::wstring saida = arquivos.size() > 1 ? caminho_inteiro(arquivos[1])
                                                   : entrada.substr(0, entrada.find_last_of(L'\\') + 1) + dvr::nome_da_saida(entrada);
    c.o.codificador = codificador.empty() ? dvr::codificador_deste_pc()
                      : codificador == "nvidia" ? dvr::Codificador::NVIDIA : dvr::Codificador::WINDOWS;
    double mostrado = 0;
    c.andar = [&](dvr::Fase f, double feito) {
        if (agora() - mostrado < 1) return;
        mostrado = agora();
        escrever("%s\n", formatar(f == dvr::Fase::LENDO         ? tr("reading %3.0f%%")
                                  : f == dvr::Fase::CONVERTENDO ? tr("converting %3.0f%%")
                                                                : tr("adjusting to the size %3.0f%%"),
                                  feito * 100).c_str());
    };
    const double comeco = agora();
    g_parar = &c.parar;
    const dvr::Convertido r = c.converter(entrada, saida);
    g_parar = nullptr;
    if (r.parou || !r.erro.empty()) {
        escrever("%s\n", r.parou ? tr("stopped, and no file was left") : r.erro.c_str());
        return 1;
    }
    // i18n: the file, the length of its video, how long the conversion took and the size of the file
    escrever("%s\n", formatar(c.o.codificador == dvr::Codificador::NVIDIA ? tr("%s: %.1f s of video in %.1f s, %.1f MB, with the NVIDIA card encoder")
                                                                          : tr("%s: %.1f s of video in %.1f s, %.1f MB, with the Windows encoder"),
                              utf8(saida).c_str(), r.segundos, agora() - comeco, r.bytes / 1e6).c_str());
    return 0;
}

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCtrlHandler(ao_ctrl_c, TRUE);
    if (!escolher_a_lingua(argc, argv)) return 2;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            uso();
            return 0;
        }
    }
    if (argc < 2) {
        uso();
        return 2;
    }
    const std::string cmd = nome_de_agora(argv[1]);
    if (cmd == "--version") {
        escrever("goggles-utils-cli %s\n", VERSION);
        return 0;
    }
    if (cmd == "--selftest") return autoteste();
    if (cmd == "list") return listar();
    if (cmd == "power") return energia(argc > 2 ? nome_de_agora(argv[2]) : "");
    if (cmd == "network") return rede(argc > 2 ? nome_de_agora(argv[2]) : "");
    if (cmd == "dvr") return converter_dvr(argc, argv);
    if (cmd != "send" && cmd != "liveview") {
        uso();
        return 2;
    }
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) {
        escrever("%s\n", tr("Winsock did not start"));
        return 1;
    }
    if (cmd == "liveview") return receber_liveview(argc, argv);
    Envio e;
    Ajustes& o = e.o;
    Fonte f;
    f.tipo = Fonte::TELA;
    std::string janela;
    bool com_mbps = false, com_fps = false;
    for (int i = 2; i < argc; i++) {
        const std::string a = nome_de_agora(argv[i]);
        auto valor = [&]() -> std::string {
            if (i + 1 >= argc) {
                escrever("%s\n", formatar(tr("missing value for %s"), argv[i]).c_str());
                exit(2);
            }
            return argv[++i];
        };
        if (a == "--monitor") f.monitor = atoi(valor().c_str());
        else if (a == "--window") janela = valor();
        else if (a == "--pattern") f.tipo = Fonte::PADRAO;
        else if (a == "--with-frame") f.so_conteudo = false;
        else if (a == "--no-pointer") e.mostrar_cursor = false;
        else if (a == "--stats") e.mostrar_medidas = true;
        else if (a == "--stats-size") e.tamanho_medidas = atoi(valor().c_str());
        else if (a == "--stats-color") {
            uint32_t cor = 0;
            if (!ler_cor(valor(), cor)) {
                escrever("%s\n", formatar(tr("the stats color must be RRGGBB, in hexadecimal, not %s"), argv[i]).c_str());
                return 2;
            }
            e.cor_medidas = cor;
        }
        else if (a == "--fps") o.fps = atoi(valor().c_str()), com_fps = true;
        else if (a == "--mbps") o.mbps = atof(valor().c_str()), com_mbps = true;
        else if (a == "--seconds") o.segundos = atof(valor().c_str());
        else if (a == "--clock") o.relogio = valor();
        else if (a == "--output") o.arquivo = valor();
        else if (a == "--log") o.registro = valor();
        else if (a == "--no-diagnostics") o.diagnostico = false;
        else if (a == "--encoder") {
            if (!read_encoder(valor(), o.encoder)) {
                escrever("%s\n", formatar(tr("the encoder is nvidia or windows, not %s"), argv[i]).c_str());
                return 2;
            }
        }
        else if (a == "--target") {
            if (!o.destino.ler(valor())) {
                escrever("%s\n", formatar(tr("the target is tinkerglass, tinkerglass-n3 or visor, with @H:P added for a test receiver, not %s"), argv[i]).c_str());
                return 2;
            }
        }
        else {
            escrever("%s\n\n", formatar(tr("unknown option: %s"), argv[i]).c_str());
            uso();
            return 2;
        }
    }
    if (!com_fps) o.fps = o.destino.frame_rates().best;
    if (!com_mbps) o.mbps = taxa_indicada(o.fps);
    if (o.fps < 1 || o.fps > 240 || o.mbps <= 0 || (o.relogio != "auto" && o.relogio != "vblank" && o.relogio != "timer") ||
        e.tamanho_medidas < TAMANHO_MEDIDAS_MIN || e.tamanho_medidas > TAMANHO_MEDIDAS_MAX) {
        uso();
        return 2;
    }
    if (!janela.empty()) {
        f.tipo = Fonte::JANELA;
        if (!achar_janela(janela, f)) {
            escrever("%s\n", formatar(tr("no window has \"%s\" in its title or program; list shows the available ones"), janela.c_str()).c_str());
            return 2;
        }
    }
    escrever("goggles-utils-cli %s\n", VERSION);
    e.avisar = [](Evento, const std::string& s) { escrever("%s\n", s.c_str()); };
    e.medir = [](const Medidas& m) {
        // i18n: how many pictures of the screen or window were new; "source down" when it cannot be captured for now
        const std::string nova = formatar(m.fonte_caida ? tr("new picture %.1f/s (source down)") : tr("new picture %.1f/s"), m.imagens);
        // i18n: the stats of each second, on one line; %s is "new picture 60.0/s"; "period" is the time between two frames
        escrever("%s\n", formatar(tr("[%4.0f s] %llu frames, %.1f/s, %.1f Mb/s | %s | between sends max %.1f ms, %llu over 1.5 periods, "
                                     "%llu skipped | encoding avg %.1f max %.1f ms, %llu took longer than the period"),
                                  m.t, (unsigned long long)m.total, m.fps, m.mbps, nova.c_str(), m.tique_max_ms, (unsigned long long)m.longos,
                                  (unsigned long long)m.pulados, m.cod_med_ms, m.cod_max_ms, (unsigned long long)m.estouros).c_str());
        for (const std::string& l : m.linhas) escrever("         %s\n", formatar(tr("the goggles sent: %s"), l.c_str()).c_str());
        if (!m.oculos.empty()) escrever("         %s\n", formatar(tr("on the goggles: %s"), m.oculos.c_str()).c_str());
    };
    g_parar = &e.parar;
    const int r = e.rodar(f);
    g_parar = nullptr;
    return r;
}
