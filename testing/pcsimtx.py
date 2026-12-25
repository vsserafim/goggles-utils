#!/usr/bin/env python3
"""pcsimtx: sends the screen or a window of the PC to Visor's PC Sim, on the Goggles 3, over USB.

A proof of concept in Python of a transmitter of our own, in place of Visor's VisorSim. The
protocol is that of Visor's PC Sim, compatible with the VisorSim of November 29, 2026, and was
checked on December 7, 2026 against a local simulated receiver and on the goggles:

    TCP to 192.168.60.2:9153, over the USB network of the goggles (9131 is that of Camera PiP)
    handshake, 16 bytes     "VMS2" + width, height and frames/s, uint32 little-endian,
                            always 1920 x 1080
    answer, 1 byte          "R", within 6 s: the decoder of the goggles is ready
    frame                   uint32 LE with the size + one H.264 Annex B access unit
    keep-alive              size 0, after 1 s without sending anything

The H.264 imitates what VisorSim asks of NVENC: preset P1 with the ultra-low latency tuning,
CBR with a one-frame buffer, GOP and IDR of one second, no B-frames, with AUD and repeated
SPS/PPS, and the VUI with the timing (num_units_in_tick 1, time_scale 2 x fps). It comes out
without SEI and without filler, which ffmpeg adds and VisorSim does not, and with one
reference frame: ffmpeg's -refs 1 leaves 2 in the SPS, and what sets 1 is -dpb_size 1.

The capture is that of Desktop Duplication, through ffmpeg's ddagrab, which on Windows 10 goes
beyond 60 frames/s. A screen or window that is not 1920 x 1080 is scaled down on the CPU,
because the scale_d3d11 of ffmpeg 8.1 did not accept the ddagrab frames; from 4K, the CPU
reached ~105 frames/s.

The goggles show each frame when it arrives, and ddagrab delivers in bursts: at 60 frames/s,
with a still screen, from 0 to 42 ms between frames. Sent as they arrived, the image was
jerky; that is why sending follows a pace, one frame per period on a fixed grid with --slack
periods of delay, and with it the image was much smoother on the goggles.

Limits of this proof of concept, which the native transmitter, the one in the windows folder of
this repository, solves: cutting the access units at the next AUD delays one frame, and the
slack two more; the window is a fixed crop of the monitor, which does not follow it if it moves
and shows whatever is on top of it; and the connection does not come back by itself.

    python testing/pcsimtx.py list                          # monitors and windows
    python testing/pcsimtx.py send                          # monitor 0, 60 frames/s, 20 Mbps
    python testing/pcsimtx.py send --window Liftoff --fps 100
    python testing/pcsimtx.py receiver --output test_video.h264  # the simulated goggles, local
    python testing/pcsimtx.py send --target 127.0.0.1:9153 --seconds 5
    python testing/pcsimtx.py --selftest                    # protocol and cutting, no ffmpeg

On the goggles, More > PC Sim has to be open before send, and VisorSim stopped: the receiver
serves one transmitter at a time. Needs ffmpeg with h264_nvenc and ddagrab in the PATH;
--selftest needs only the standard library.
"""

import argparse
import queue
import socket
import struct
import subprocess
import sys
import threading
import time

OCULOS = "192.168.60.2"
PORTA_PCSIM = 9153
LARGURA, ALTURA = 1920, 1080
MARCA = b"VMS2"
MARCA_DIAGNOSTICO = b"VMS3"  # asks for the VSCAN and VHUD lines; the native one, in the windows folder, reads them
PRONTO = b"R"
PRAZO_PRONTO_S = 6.0
INTERVALO_VIDA_S = 1.0
SINAL_DE_VIDA = b"\x00\x00\x00\x00"
MAIOR_QUADRO = 16 * 1024 * 1024
INICIO_DE_QUADRO = b"\x00\x00\x01\x09"  # start code + NAL 9, the AUD


class ErroDosOculos(Exception):
    """The receiver refused, did not answer or gave an answer that is not in the protocol."""


def cumprimento(fps):
    return MARCA + struct.pack("<III", LARGURA, ALTURA, fps)


class SeparadorDeQuadros:
    """Cuts the H.264 Annex B into access units at the AUD that opens each one.

    A unit only closes when the AUD of the next one arrives, and the end of the stream comes out
    with esvaziar(). The zero byte of a 4-byte start code goes with the unit that it opens.
    """

    def __init__(self):
        self._buf = bytearray()
        self._busca = 0

    def alimentar(self, dados):
        self._buf += dados
        prontos = []
        while True:
            i = self._buf.find(INICIO_DE_QUADRO, self._busca)
            if i < 0:
                self._busca = max(self._busca, len(self._buf) - len(INICIO_DE_QUADRO) + 1)
                return prontos
            corte = i - 1 if i > 0 and self._buf[i - 1] == 0 else i
            if corte > 0:
                prontos.append(bytes(self._buf[:corte]))
                del self._buf[:corte]
            self._busca = i - corte + len(INICIO_DE_QUADRO)

    def esvaziar(self):
        resto, self._buf, self._busca = bytes(self._buf), bytearray(), 0
        return resto


class Transmissor:
    """The connection to PC Sim: handshake, frames and keep-alive."""

    def __init__(self, host, porta, fps):
        self._destino = (host, porta)
        self._fps = fps
        self._sock = None
        self._ultimo_envio = 0.0
        self.recebidos_depois = 0

    def conectar(self, prazo_conexao_s=3.0):
        try:
            self._sock = socket.create_connection(self._destino, timeout=prazo_conexao_s)
        except ConnectionRefusedError:
            raise ErroDosOculos("the goggles refused the connection at %s:%d: open More > PC Sim on them"
                                % self._destino) from None
        except OSError as e:
            raise ErroDosOculos("no route to %s:%d (%s): are the goggles on USB, with the USB "
                                "network set up?" % (*self._destino, e)) from None
        self._sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self._sock.sendall(cumprimento(self._fps))
        self._sock.settimeout(PRAZO_PRONTO_S)
        try:
            resposta = self._sock.recv(1)
        except socket.timeout:
            raise ErroDosOculos("the goggles did not answer the handshake within %.0f s" % PRAZO_PRONTO_S) from None
        if resposta != PRONTO:
            raise ErroDosOculos("the answer to the handshake is not in the protocol: %r" % resposta)
        self._sock.settimeout(None)
        self._ultimo_envio = time.monotonic()
        threading.Thread(target=self._escutar, daemon=True).start()

    def _escutar(self):
        """VisorSim reads nothing after the R. If the goggles send something, it is reported."""
        try:
            while True:
                d = self._sock.recv(4096)
                if not d:
                    return
                if self.recebidos_depois == 0:
                    print("the goggles sent after the R: %s" % d[:64].hex(), file=sys.stderr)
                self.recebidos_depois += len(d)
        except OSError:
            return

    def enviar_quadro(self, quadro):
        self._sock.sendall(struct.pack("<I", len(quadro)) + quadro)
        self._ultimo_envio = time.monotonic()

    def sinal_de_vida_se_preciso(self):
        if time.monotonic() - self._ultimo_envio >= INTERVALO_VIDA_S:
            self._sock.sendall(SINAL_DE_VIDA)
            self._ultimo_envio = time.monotonic()

    def fechar(self):
        if self._sock:
            try:
                self._sock.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            self._sock.close()
            self._sock = None


class Compasso:
    """When to send each frame: one per period, on a fixed grid, delayed by `folga` (the slack)
    periods against the irregular rhythm of ddagrab, which on December 7, 2026 gave intervals of
    0 to 42 ms at 60 frames/s with a still screen. A frame that arrives after its slot goes
    right away and counts as late; one that arrives more than one period later restarts the grid.
    With slack 0, each frame goes as soon as it arrives."""

    def __init__(self, fps, folga):
        self._periodo = 1.0 / fps
        self._folga = folga
        self._vaga = None
        self.atrasados = 0

    def hora_de_mandar(self, chegada):
        if self._folga == 0:
            return chegada
        if self._vaga is None or chegada > self._vaga + self._periodo:
            if self._vaga is not None:
                self.atrasados += 1
            self._vaga = chegada + self._folga * self._periodo
        elif chegada > self._vaga:
            self.atrasados += 1
            self._vaga = chegada
        hora = self._vaga
        self._vaga += self._periodo
        return hora


# --- Monitors and windows, through DXGI and user32 --------------------------------------

def _dxgi_saidas():
    """The outputs of adapter 0, in the order of the output_idx of ddagrab: (name, x, y, width, height)."""
    import ctypes
    import uuid
    from ctypes import wintypes

    class Desc(ctypes.Structure):
        _fields_ = [("nome", wintypes.WCHAR * 32), ("rect", wintypes.RECT),
                    ("ligada", wintypes.BOOL), ("rotacao", ctypes.c_uint), ("monitor", wintypes.HMONITOR)]

    def metodo(obj, indice, *argtypes):
        vtbl = ctypes.cast(obj, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        return ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_void_p, *argtypes)(vtbl[indice])

    iid = (ctypes.c_byte * 16).from_buffer_copy(uuid.UUID("770aae78-f26f-4dba-a829-253c83d1b387").bytes_le)
    fabrica = ctypes.c_void_p()
    if ctypes.windll.dxgi.CreateDXGIFactory1(ctypes.byref(iid), ctypes.byref(fabrica)) < 0:
        raise OSError("CreateDXGIFactory1 failed")
    adaptador = ctypes.c_void_p()
    if metodo(fabrica, 12, ctypes.c_uint, ctypes.c_void_p)(fabrica, 0, ctypes.byref(adaptador)) < 0:
        raise OSError("no DXGI adapter")
    saidas = []
    while True:
        saida = ctypes.c_void_p()
        if metodo(adaptador, 7, ctypes.c_uint, ctypes.c_void_p)(adaptador, len(saidas), ctypes.byref(saida)) < 0:
            break
        d = Desc()
        metodo(saida, 7, ctypes.c_void_p)(saida, ctypes.byref(d))
        metodo(saida, 2)(saida)
        r = d.rect
        saidas.append((d.nome, r.left, r.top, r.right - r.left, r.bottom - r.top))
    metodo(adaptador, 2)(adaptador)
    metodo(fabrica, 2)(fabrica)
    return saidas


def _janelas():
    """Visible windows with a title: (title, x, y, width, height) of the client area, in physical pixels."""
    import ctypes
    from ctypes import wintypes
    u = ctypes.windll.user32
    achadas = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cada(hwnd, _):
        n = u.GetWindowTextLengthW(hwnd)
        if n and u.IsWindowVisible(hwnd) and not u.IsIconic(hwnd):
            titulo = ctypes.create_unicode_buffer(n + 1)
            u.GetWindowTextW(hwnd, titulo, n + 1)
            r, p = wintypes.RECT(), wintypes.POINT(0, 0)
            u.GetClientRect(hwnd, ctypes.byref(r))
            u.ClientToScreen(hwnd, ctypes.byref(p))
            if r.right >= 320 and r.bottom >= 180:
                achadas.append((titulo.value, p.x, p.y, r.right, r.bottom))
        return True

    u.EnumWindows(cada, 0)
    return achadas


def _pixels_fisicos():
    import ctypes
    try:
        ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # per monitor, v2
    except (AttributeError, OSError):
        pass


def origem_da_janela(trecho):
    """(output_idx, (x, y, width, height) within the monitor) of the window whose title contains the text."""
    _pixels_fisicos()
    achadas = [j for j in _janelas() if trecho.lower() in j[0].lower()]
    if len(achadas) != 1:
        nomes = "; ".join(j[0] for j in achadas) or "none"
        raise SystemExit("the text %r has to match a single window, and it matched: %s" % (trecho, nomes))
    titulo, x, y, w, h = achadas[0]
    for i, (_, mx, my, mw, mh) in enumerate(_dxgi_saidas()):
        if mx <= x and my <= y and x + w <= mx + mw and y + h <= my + mh:
            return i, (x - mx, y - my, w & ~1, h & ~1), titulo
    raise SystemExit("the window %r does not fit whole in a single monitor" % titulo)


# --- Encoding ---------------------------------------------------------------------------

def comando_ffmpeg(saida, fps, mbps, recorte=None, tamanho_monitor=(LARGURA, ALTURA),
                   cursor=False, segundos=None):
    """The ffmpeg that captures, encodes like VisorSim and writes the Annex B to the standard output."""
    fonte = "ddagrab=output_idx=%d:framerate=%d:draw_mouse=%d" % (saida, fps, int(cursor))
    largura, altura = tamanho_monitor
    if recorte:
        x, y, largura, altura = recorte
        fonte += ":offset_x=%d:offset_y=%d:video_size=%dx%d" % (x, y, largura, altura)
    cmd = ["ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "warning", "-f", "lavfi", "-i", fonte]
    if (largura, altura) != (LARGURA, ALTURA):
        cmd += ["-vf", "hwdownload,format=bgra,scale=%d:%d:flags=bilinear" % (LARGURA, ALTURA)]
    bits = int(mbps * 1_000_000)
    cmd += ["-c:v", "h264_nvenc", "-preset", "p1", "-tune", "ull", "-profile:v", "high",
            "-rc", "cbr", "-b:v", str(bits), "-maxrate", str(bits), "-bufsize", str(bits // fps),
            "-g", str(fps), "-bf", "0", "-dpb_size", "1", "-delay", "0", "-aud", "1",
            "-bsf:v", "filter_units=remove_types=6|12,h264_metadata=tick_rate=%d" % (2 * fps)]
    if segundos:
        cmd += ["-t", str(segundos)]
    return cmd + ["-flush_packets", "1", "-f", "h264", "pipe:1"]


def _ler_quadros(proc, fila):
    separador = SeparadorDeQuadros()
    while True:
        dados = proc.stdout.read(1 << 16)
        if not dados:
            break
        for quadro in separador.alimentar(dados):
            fila.put((quadro, time.monotonic()))
    resto = separador.esvaziar()
    if resto:
        fila.put((resto, time.monotonic()))
    fila.put(None)


def enviar(args):
    _pixels_fisicos()
    if args.janela:
        saida, recorte, titulo = origem_da_janela(args.janela)
        print("window %r: monitor %d, crop %s" % (titulo, saida, recorte))
        tamanho = recorte[2:]
    else:
        saida, recorte = args.monitor, None
        saidas = _dxgi_saidas()
        if saida >= len(saidas):
            raise SystemExit("there is no monitor %d; list shows the ones there are" % saida)
        tamanho = saidas[saida][3:]
        print("monitor %d, %s, %dx%d" % (saida, saidas[saida][0], *tamanho))
    host, _, porta = args.destino.partition(":")
    tx = Transmissor(host, int(porta or PORTA_PCSIM), args.fps)
    try:
        tx.conectar()
    except ErroDosOculos as e:
        raise SystemExit(str(e))
    print("connected to %s, R received; %d frames/s, %g Mbps" % (args.destino, args.fps, args.mbps))
    cmd = comando_ffmpeg(saida, args.fps, args.mbps, recorte, tamanho, args.cursor, args.segundos)
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, bufsize=0)
    fila = queue.Queue(maxsize=4 * args.fps)
    threading.Thread(target=_ler_quadros, args=(proc, fila), daemon=True).start()
    quadros = bytes_ = 0
    janela_ini, quadros_ini, bytes_ini = time.monotonic(), 0, 0
    periodo_ms, ultimo, intervalos = 1000 / args.fps, None, []
    compasso = Compasso(args.fps, args.folga)
    try:
        while True:
            try:
                item = fila.get(timeout=INTERVALO_VIDA_S / 4)
            except queue.Empty:
                tx.sinal_de_vida_se_preciso()
                continue
            if item is None:
                break
            quadro, chegada = item
            espera = compasso.hora_de_mandar(chegada) - time.monotonic()
            if espera > 0:
                time.sleep(espera)
            tx.enviar_quadro(quadro)
            quadros += 1
            bytes_ += len(quadro)
            agora = time.monotonic()
            if ultimo is not None:
                intervalos.append((agora - ultimo) * 1000)
            ultimo = agora
            if agora - janela_ini >= 5:
                dt = agora - janela_ini
                irregulares = sum(1 for i in intervalos if i > 1.5 * periodo_ms)
                print("%d frames, %.1f frames/s, %.1f Mbps; longest sending interval %.1f ms, "
                      "%d above 1.5 periods, %d too late for the slack" % (
                          quadros, (quadros - quadros_ini) / dt, (bytes_ - bytes_ini) * 8 / dt / 1e6,
                          max(intervalos, default=0), irregulares, compasso.atrasados))
                janela_ini, quadros_ini, bytes_ini, intervalos = agora, quadros, bytes_, []
                compasso.atrasados = 0
    except KeyboardInterrupt:
        print("interrupted")
    except OSError as e:
        print("the connection dropped: %s" % e, file=sys.stderr)
    finally:
        proc.kill()
        proc.wait()
        tx.fechar()
    print("end: %d frames, %.1f MB; the goggles sent %d bytes after the R"
          % (quadros, bytes_ / 1e6, tx.recebidos_depois))
    return 0


# --- The simulated receiver -------------------------------------------------------------

def receber(servidor, saida=None, segundos=None, avisar=print):
    """Serves one transmitter on a socket that is already listening, like PC Sim: checks the handshake,
    answers R and keeps the frames. With the VMS3 handshake, sends the VSCAN and VHUD diagnostic
    lines every second, made up, to test whoever reads them. Returns the summary."""
    conexao, _ = servidor.accept()
    conexao.settimeout(5)

    def ler(n):
        b = bytearray()
        while len(b) < n:
            d = conexao.recv(n - len(b))
            if not d:
                raise EOFError
            b += d
        return bytes(b)

    resumo = {"cumprimento": None, "quadros": 0, "sinais_de_vida": 0, "bytes": 0, "tamanhos": []}
    arquivo = open(saida, "wb") if saida else None
    inicio = time.monotonic()
    try:
        c = ler(16)
        marca, (largura, altura, fps) = c[:4], struct.unpack("<III", c[4:])
        resumo["cumprimento"] = (marca, largura, altura, fps)
        avisar("handshake %r %dx%d %d frames/s (%s)" % (marca, largura, altura, fps, c.hex()))
        if marca not in (MARCA, MARCA_DIAGNOSTICO) or (largura, altura) != (LARGURA, ALTURA):
            raise ErroDosOculos("the handshake is not in the protocol")
        conexao.sendall(PRONTO)
        diagnostico_ate = inicio
        while not segundos or time.monotonic() - inicio < segundos:
            n, = struct.unpack("<I", ler(4))
            if n == 0:
                resumo["sinais_de_vida"] += 1
                continue
            if n > MAIOR_QUADRO:
                raise ErroDosOculos("invalid frame size: %d" % n)
            quadro = ler(n)
            resumo["quadros"] += 1
            resumo["bytes"] += n
            if marca == MARCA_DIAGNOSTICO and time.monotonic() - diagnostico_ate >= 1:
                # Lines in the format that VisorSim reads, with the counters of this receiver and a
                # made-up scan of 100 Hz, to test whoever reads them.
                diagnostico_ate = time.monotonic()
                t_ms = int((diagnostico_ate - inicio) * 1000) + 1
                conexao.sendall(b"VSCAN %d %d !\nVHUD %d %d %d %d 0 !\n" % (
                    t_ms, t_ms // 10, t_ms, resumo["quadros"], resumo["bytes"], resumo["quadros"]))
            resumo["tamanhos"].append(n)
            if arquivo:
                arquivo.write(quadro)
    except (EOFError, ConnectionError, socket.timeout):
        pass
    finally:
        if arquivo:
            arquivo.close()
        conexao.close()
    resumo["duracao_s"] = time.monotonic() - inicio
    return resumo


def receptor(args):
    servidor = socket.create_server(("127.0.0.1", args.porta))
    print("simulated receiver at 127.0.0.1:%d, waiting for a transmitter" % args.porta)
    r = receber(servidor, args.saida, args.segundos)
    servidor.close()
    t = r["tamanhos"]
    print("%d frames, %d keep-alives, %.1f MB in %.1f s; frames of %d to %d bytes"
          % (r["quadros"], r["sinais_de_vida"], r["bytes"] / 1e6, r["duracao_s"],
             min(t) if t else 0, max(t) if t else 0))
    return 0


def listar(_args):
    _pixels_fisicos()
    print("monitors (output_idx of ddagrab):")
    for i, (nome, x, y, w, h) in enumerate(_dxgi_saidas()):
        print("  %d  %s  %dx%d at (%d, %d)" % (i, nome, w, h, x, y))
    print("visible windows (client area in physical pixels):")
    for titulo, x, y, w, h in _janelas():
        print("  %dx%d at (%d, %d)  %s" % (w, h, x, y, titulo))
    return 0


# --- Self-test --------------------------------------------------------------------------

def autoteste():
    ok = True

    def confere(cond, msg):
        nonlocal ok
        print(("  ok   " if cond else "  FAIL ") + msg)
        ok = ok and cond

    confere(cumprimento(60).hex() == "564d533280070000380400003c000000",
            "handshake at 60 frames/s compatible with that of VisorSim")

    q1 = (b"\x00\x00\x00\x01\x09\x10" + b"\x00\x00\x00\x01\x67\x64\x00\x2a"
          + b"\x00\x00\x00\x01\x68\xee" + b"\x00\x00\x01\x65\x88\x84\x00\x00\x03\x01")
    q2 = b"\x00\x00\x00\x01\x09\x30" + b"\x00\x00\x01\x41\x9a\x00\x00\x03\x00\x07"
    q3 = b"\x00\x00\x01\x09\x30" + b"\x00\x00\x01\x41\x9b\x21"
    fluxo = q1 + q2 + q3
    for passo in (1, 2, 3, 5, 7, len(fluxo)):
        s, saidos = SeparadorDeQuadros(), []
        for i in range(0, len(fluxo), passo):
            saidos += s.alimentar(fluxo[i:i + passo])
        saidos.append(s.esvaziar())
        confere(saidos == [q1, q2, q3], "cutting at the AUD in pieces of %d bytes" % passo)

    c = Compasso(50, 2)
    horas = [round(c.hora_de_mandar(t), 3) for t in (0.0, 0.030, 0.031, 0.032, 0.090, 0.091, 0.200)]
    confere(horas == [0.04, 0.06, 0.08, 0.1, 0.12, 0.14, 0.24] and c.atrasados == 1,
            "pace: a burst goes out on the 20 ms grid, and the 109 ms gap restarts the grid")
    c = Compasso(50, 2)
    horas = [round(c.hora_de_mandar(t), 3) for t in (0.0, 0.065, 0.070)]
    confere(horas == [0.04, 0.065, 0.085] and c.atrasados == 1,
            "pace: a frame that misses its slot goes right away and counts as late")
    confere(Compasso(50, 0).hora_de_mandar(0.123) == 0.123, "pace with slack 0 sends on arrival")

    cmd = " ".join(comando_ffmpeg(0, 60, 20))
    confere("tick_rate=120" in cmd and "-aud 1" in cmd and "-bf 0" in cmd and "-g 60" in cmd
            and "scale=" not in cmd, "ffmpeg of the 1920 x 1080 monitor, not scaled down")
    cmd = " ".join(comando_ffmpeg(1, 100, 20, recorte=(10, 20, 1600, 900)))
    confere("video_size=1600x900" in cmd and "scale=1920:1080" in cmd and "tick_rate=200" in cmd,
            "ffmpeg of a 1600 x 900 window, scaled to 1920 x 1080")

    servidor = socket.create_server(("127.0.0.1", 0))
    porta = servidor.getsockname()[1]
    resultado = {}
    t = threading.Thread(target=lambda: resultado.update(receber(servidor, avisar=lambda _m: None)))
    t.start()
    tx = Transmissor("127.0.0.1", porta, 60)
    tx.conectar()
    for q in (q1, q2):
        tx.enviar_quadro(q)
    fim = time.monotonic() + 1.3
    while time.monotonic() < fim:
        tx.sinal_de_vida_se_preciso()
        time.sleep(0.05)
    tx.enviar_quadro(q3)
    tx.fechar()
    t.join(5)
    servidor.close()
    confere(resultado.get("cumprimento") == (MARCA, LARGURA, ALTURA, 60)
            and resultado.get("quadros") == 3 and resultado.get("sinais_de_vida") == 1
            and resultado.get("tamanhos") == [len(q1), len(q2), len(q3)],
            "end to end: handshake, R, three frames and one keep-alive in 1.3 s idle")

    servidor = socket.create_server(("127.0.0.1", 0))
    porta = servidor.getsockname()[1]

    def recusa():
        c, _ = servidor.accept()
        c.recv(16)
        c.sendall(b"X")
        c.close()
    t = threading.Thread(target=recusa)
    t.start()
    try:
        Transmissor("127.0.0.1", porta, 60).conectar()
        confere(False, "an answer other than R is an error")
    except ErroDosOculos as e:
        confere("b'X'" in str(e), "an answer other than R is an error")
    t.join(5)
    servidor.close()

    servidor = socket.create_server(("127.0.0.1", 0))
    porta = servidor.getsockname()[1]
    servidor.close()
    try:
        Transmissor("127.0.0.1", porta, 60).conectar()
        confere(False, "a closed port gives the message to open PC Sim")
    except ErroDosOculos as e:
        confere("PC Sim" in str(e), "a closed port gives the message to open PC Sim")

    print("\n" + ("SELFTEST_OK" if ok else "SELFTEST_FAILED"))
    return 0 if ok else 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--selftest", action="store_true", help="protocol and cutting, without ffmpeg or goggles")
    sub = ap.add_subparsers(dest="comando")
    sub.add_parser("list", help="monitors and windows")
    e = sub.add_parser("send", help="sends the screen or a window to the goggles")
    e.add_argument("--monitor", type=int, default=0, help="output_idx of ddagrab (0)")
    e.add_argument("--window", dest="janela", metavar="TEXT", help="part of the title of the window, instead of the monitor")
    e.add_argument("--fps", type=int, default=60, help="frames per second (60)")
    e.add_argument("--mbps", type=float, default=20, help="bitrate of the H.264 (20, that of VisorSim)")
    e.add_argument("--target", dest="destino", metavar="HOST:PORT", default="%s:%d" % (OCULOS, PORTA_PCSIM),
                   help="where PC Sim is (%s:%d)" % (OCULOS, PORTA_PCSIM))
    e.add_argument("--seconds", dest="segundos", metavar="S", type=float, help="stops after this long")
    e.add_argument("--cursor", action="store_true", help="draws the mouse cursor")
    e.add_argument("--slack", dest="folga", metavar="N", type=int, default=2,
                   help="periods of delay to send at an even pace (2); 0 sends as soon as it arrives")
    r = sub.add_parser("receiver", help="local simulated receiver, to test without the goggles")
    r.add_argument("--port", dest="porta", metavar="PORT", type=int, default=PORTA_PCSIM, help="where it listens (%d)" % PORTA_PCSIM)
    r.add_argument("--output", dest="saida", metavar="FILE", help="writes the frames to this .h264")
    r.add_argument("--seconds", dest="segundos", metavar="S", type=float, help="stops after this long")
    args = ap.parse_args()
    if args.selftest:
        return autoteste()
    acoes = {"list": listar, "send": enviar, "receiver": receptor}
    if args.comando not in acoes:
        ap.print_help()
        return 2
    return acoes[args.comando](args)


if __name__ == "__main__":
    sys.exit(main())
