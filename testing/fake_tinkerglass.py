#!/usr/bin/env python3
"""fake_tinkerglass: the simulated goggles with Tinkerglass, over TCP: the control link and, inside it, PC
Display, which receives VTX, and Screen Cast, which sends LiveView. The two run together on the same connection.

Checks each message against what the protocols require. In VTX, writes the H.264 that arrived and answers with the times
of a PC Display that took --latency to show each frame, on a clock that is --ahead seconds ahead. In LiveView, repeats
the video given in --liveview; without it, the goggles do not have Screen Cast. Only the standard library.

    python testing/fake_liveview.py generate video.h264 --seconds 10 --fps 30
    python testing/fake_tinkerglass.py --output received.h264 --liveview video.h264 --seconds 20
    goggles-utils-cli send --target tinkerglass@127.0.0.1:9170 --seconds 5
    goggles-utils-cli liveview --source tinkerglass@127.0.0.1:9170 --seconds 5

And the faults, one at a time, to see what VTX and LiveView say and do:

    --fault no-app         neither of the two is installed
    --fault protocol       Tinkerglass speaks another version of the link
    --fault mod-protocol   Screen Cast speaks another version of its own
    --fault refuse         PC Display refuses the video, and Screen Cast does not start
    --fault no-video       Screen Cast opens, and sends no picture
    --fault quiet          stops answering after 2 s of video, without closing, only once
    --fault close          whoever is wearing the goggles closes both after 2 s of video
    --fault drop           the goggles drop off USB after 2 s of video, only once, and come back
    --fault die            Screen Cast dies after 2 s of video, only once
    --fault pause          Screen Cast goes 4 s without a picture after 2 s of video
    --fault slow           reads the VTX video slower than it arrives
"""

import argparse
import socket
import struct
import sys
import threading
import time

from fake_liveview import unidades

CANAIS = {"pcdisplay": 3, "screencast": 4}
PROCESSOS = {"pcdisplay": 4321, "screencast": 4322}
ARGUMENTOS = {"pcdisplay": [b"-1"], "screencast": []}


def varint(v):
    b = bytearray()
    while v >= 0x80:
        b.append(v & 0x7F | 0x80)
        v >>= 7
    b.append(v)
    return bytes(b)


def num(campo, v):
    return varint(campo << 3) + varint(v) if v else b""


def dados(campo, b):
    b = b.encode() if isinstance(b, str) else b
    return varint(campo << 3 | 2) + varint(len(b)) + b


def campos(b):
    """The fields of a message, by number; a repeated one goes in a list."""
    r, i = {}, 0

    def ler():
        nonlocal i
        v = d = 0
        while True:
            x = b[i]
            i += 1
            v |= (x & 0x7F) << d
            d += 7
            if not x & 0x80:
                return v

    while i < len(b):
        chave = ler()
        assert chave & 7 in (0, 2), f"unexpected field type {chave & 7}"
        if chave & 7 == 0:
            v = ler()
        else:
            n = ler()
            v = b[i : i + n]
            assert len(v) == n, "message cut short"
            i += n
        r.setdefault(chave >> 3, []).append(v)
    return r


class Oculos:
    def __init__(self, s, args, saida, vez, liveview):
        self.s, self.args, self.saida, self.vez, self.liveview = s, args, saida, vez, liveview
        self.trinco = threading.Lock()
        self.registros = {c: b"" for c in CANAIS.values()}
        self.abertos = set()
        self.quadros = self.bytes = self.inteiros = self.sinais = self.mandadas = 0
        self.ultimo_pts = 0
        self.configurado = self.calado = False
        self.inicio_do_video = None

    def relogio(self, atraso=0.0):
        return int((time.perf_counter() + self.args.adiantado + atraso) * 1e6)

    def mandar(self, canal, b):
        with self.trinco:
            if not self.calado:
                self.s.sendall(struct.pack("<BBBBI", 0x54, 1, canal, 0, len(b)) + b)

    def responder(self, id_, codigo=0, texto="", resto=b""):
        self.mandar(0, dados(2, num(1, id_) + num(2, codigo) + (dados(3, texto) if texto else b"") + resto))

    def registro(self, envelope, mod="pcdisplay"):
        b = struct.pack(">I", len(envelope)) + envelope
        for i in range(0, len(b), 65536):
            self.mandar(CANAIS[mod], b[i : i + 65536])

    def fechar(self, mod, por_que):
        if mod in self.abertos:
            self.abertos.discard(mod)
            self.mandar(0, dados(3, dados(7, num(1, CANAIS[mod]) + dados(2, por_que))))

    def exatos(self, n):
        b = bytearray()
        while len(b) < n:
            p = self.s.recv(n - len(b))
            if not p:
                raise EOFError
            b += p
        return bytes(b)

    def defeito(self):
        """What happens at 2 s of video, of either one."""
        if not self.inicio_do_video or time.perf_counter() - self.inicio_do_video < 2:
            return
        qual = self.args.defeito
        if qual in ("quiet", "drop") and self.vez > 1:
            return
        if qual == "quiet" and not self.calado:
            print("going quiet")
            self.calado = True
        elif qual == "drop":
            print("dropping")
            self.s.shutdown(socket.SHUT_RDWR)
        elif qual == "close":
            print("closing whatever is open")
            self.inicio_do_video = None
            self.fim_do_screen_cast("the bridge was stopped")
            self.fechar("pcdisplay", "fake goggles: channel closed")

    def atender(self):
        fim_do_cumprimento = False
        while True:
            marca, versao, canal, zero, n = struct.unpack("<BBBBI", self.exatos(8))
            assert (marca, versao, zero) == (0x54, 1, 0) and n <= 65536, "the link frame is not in the format"
            b = self.exatos(n)
            if canal == 0:
                assert n <= 16384, "the link message is too big"
                m = campos(b)
                if 1 in m:
                    ola = campos(m[1][0])
                    assert ola[1] == [2] and ola[2] == [2], f"unexpected handshake: {ola}"
                    assert not fim_do_cumprimento, "one handshake too many, which drops whoever is already using the connection"
                    print("handshake from", ola[3][0].decode())
                    protocolo = 3 if self.args.defeito == "protocol" else 2
                    self.mandar(0, dados(1, num(1, protocolo) + dados(2, "0.0.0-fake")))
                    fim_do_cumprimento = True
                else:
                    assert fim_do_cumprimento, "request before the handshake"
                    self.pedido(campos(m[2][0]))
            else:
                assert canal in self.registros, f"channel {canal}, which I did not open"
                r = self.registros[canal] + b
                while len(r) >= 4 and len(r) >= 4 + (t := struct.unpack(">I", r[:4])[0]):
                    um, r = r[4 : 4 + t], r[4 + t :]
                    self.do_pc(campos(um)) if canal == CANAIS["pcdisplay"] else self.ao_screen_cast(um)
                self.registros[canal] = r
            if self.args.defeito == "slow" and self.configurado:
                time.sleep(len(b) / 200e3)
            self.defeito()

    def pedido(self, p):
        id_ = p[1][0]
        if 2 in p:
            iniciar = campos(p[2][0])
            mod = iniciar[1][0].decode()
            assert mod in CANAIS and iniciar.get(2, []) == ARGUMENTOS[mod] and iniciar[3] == [1], f"unexpected start: {iniciar}"
            if self.args.defeito == "no-app" or (mod == "screencast" and not self.liveview):
                return self.responder(id_, 3, "no such app")
            time.sleep(0.3)
            self.responder(id_, resto=dados(4, num(1, PROCESSOS[mod]) + num(2, 1)))
        elif 37 in p:
            abrir = campos(p[37][0])
            mod = abrir[1][0].decode()
            assert mod in CANAIS and abrir[2] == [PROCESSOS[mod]] and mod not in self.abertos, f"unexpected channel: {abrir}"
            self.abertos.add(mod)
            self.registros[CANAIS[mod]] = b""
            self.responder(id_, resto=dados(20, num(1, CANAIS[mod])))
            if mod == "pcdisplay":
                self.registro(dados(59, num(1, 4) + num(2, 1920) + num(3, 1080) + num(4, 2) + num(6, 365)))
        elif 38 in p:
            self.abertos -= {m for m, c in CANAIS.items() if c == campos(p[38][0])[1][0]}
            self.responder(id_)
        else:
            raise AssertionError(f"unknown request: {p}")

    def ao_screen_cast(self, r):
        if r[:4] == b"HELO":
            versao, numero, formato, escala, fps = struct.unpack(">5I", r[4:])
            assert (versao, formato, escala, fps) == (5, 1, 0, 0), f"unexpected request to Screen Cast: {r.hex()}"
            versao = 6 if self.args.defeito == "mod-protocol" else 5
            self.registro(b"INFO" + struct.pack(">6I", versao, numero, 1920, 1080, 30, 1), "screencast")
            if versao != 5:
                self.fim_do_screen_cast("fake goggles: protocol version not accepted")
            elif self.args.defeito == "refuse":
                self.fim_do_screen_cast("fake goggles: no video source")
            else:
                threading.Thread(target=self.transmitir, daemon=True).start()
        elif r == b"QUIT":
            print("the PC asked to end Screen Cast")
            self.fim_do_screen_cast("fake goggles: closed as the PC asked")
        else:
            raise AssertionError(f"unknown record in Screen Cast: {r[:4]}")

    def fim_do_screen_cast(self, por_que):
        if "screencast" in self.abertos:
            self.registro(b"DONE" + por_que.encode(), "screencast")
            self.fechar("screencast", "fake goggles: channel closed")

    def transmitir(self):
        """LiveView, at the pace of --fps, with the measurements of each second."""
        inicio = medido = time.perf_counter()
        tique = proxima = no_segundo = 0
        esperando = True  # like the real one, it only starts and only comes back on a full picture
        try:
            while "screencast" in self.abertos:
                t = time.perf_counter()
                if t - medido >= 1:
                    # The real one counts in the first second what it dropped while waiting for that picture; here, 7.
                    largadas = 7 if medido == inicio else 0
                    self.registro(b"STAT" + struct.pack(">Q11I", self.relogio(), 1000, no_segundo, no_segundo, largadas, *[0] * 7), "screencast")
                    medido, no_segundo = t, 0
                unidade = self.liveview[proxima % len(self.liveview)]
                proxima += 1
                if self.args.defeito == "no-video" or (self.args.defeito == "pause" and 2 <= t - inicio < 6):
                    esperando = True
                elif not esperando or b"\0\0\1\x67" in unidade[:64]:
                    esperando = False
                    self.inicio_do_video = self.inicio_do_video or t
                    self.registro(b"FRAM" + struct.pack(">QI", self.relogio(), self.mandadas) + unidade, "screencast")
                    self.mandadas += 1
                    no_segundo += 1
                if self.args.defeito == "die" and t - inicio > 2:
                    print("Screen Cast died")
                    self.args.defeito = None
                    return self.fechar("screencast", "fake goggles: channel closed")
                self.defeito()
                tique += 1
                time.sleep(max(0, inicio + tique / self.args.fps - time.perf_counter()))
        except OSError:
            pass

    def do_pc(self, e):
        if 51 in e:
            self.sinais += 1
            self.registro(dados(57, num(1, campos(e[51][0])[1][0]) + num(2, self.relogio())))
        elif 65 in e:
            assert e[1][0].decode().isdigit() and campos(e[65][0]) == {}, "the configuration is not that of H.264 in 2D"
            self.registro(dados(1, e[1][0]) + dados(66, num(2, 2 if self.args.defeito == "refuse" else 0)))
            self.configurado = self.args.defeito != "refuse"
        elif 50 in e:
            self.video(campos(e[50][0]))
        elif 52 in e:
            assert campos(e[52][0])[1] == [2], "unexpected control"
            print("the PC asked to end PC Display")
            self.fechar("pcdisplay", "fake goggles: channel closed")
        else:
            raise AssertionError(f"unknown record: {list(e)}")

    def video(self, v):
        assert self.configurado, "video before the confirmation"
        pts, inteiro, au = v[1][0], v.get(3, [0])[0], v[4][0]
        assert 2 not in v, "the codec is not the agreed one"
        assert pts > self.ultimo_pts, "the time of the frame did not advance"
        tipos = {au[i + 3] & 31 for i in range(len(au) - 3) if au[i : i + 3] == b"\0\0\1"} if self.quadros < 300 else None
        if tipos is not None:
            assert (5 in tipos) == bool(inteiro), f"the full-frame mark does not match the NALs {tipos}"
            assert not inteiro or {7, 8} <= tipos, "IDR without the SPS and the PPS"
        if not self.quadros:
            assert inteiro, "the first frame is not an IDR"
            self.inicio_do_video = self.inicio_do_video or time.perf_counter()
        self.ultimo_pts = pts
        self.quadros += 1
        self.inteiros += inteiro
        self.bytes += len(au)
        if self.saida:
            self.saida.write(au)
        lat = self.args.latencia / 1e3
        self.registro(dados(58, num(1, pts) + num(2, self.relogio()) + num(3, self.relogio(lat)) + num(4, 2700) + num(6, 1)))


def main():
    sys.stdout.reconfigure(encoding="utf-8", line_buffering=True)
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--port", dest="porta", metavar="PORT", type=int, default=9170, help="where they wait for the app (9170)")
    a.add_argument("--output", dest="saida", metavar="FILE", help="writes the H.264 that arrived from VTX")
    a.add_argument("--liveview", metavar="FILE", help="the H.264 that Screen Cast sends, from fake_liveview.py generate")
    a.add_argument("--fps", type=float, default=45, help="LiveView units per second (45)")
    a.add_argument("--seconds", dest="segundos", metavar="S", type=float, default=10, help="how long it waits for connections, in total (10)")
    a.add_argument("--latency", dest="latencia", metavar="MS", type=float, default=12, help="ms from receiving to the screen (12)")
    a.add_argument("--ahead", dest="adiantado", metavar="S", type=float, default=1000, help="s that the clock of the goggles is ahead (1000)")
    a.add_argument("--fault", dest="defeito", choices=["no-app", "protocol", "mod-protocol", "refuse", "no-video", "quiet", "close", "drop",
                                                       "die", "pause", "slow"], help="misbehaves on purpose: see the list above")
    args = a.parse_args()
    fim = time.monotonic() + args.segundos
    saida = open(args.saida, "wb") if args.saida else None
    liveview = None
    if args.liveview:
        with open(args.liveview, "rb") as f:
            liveview = list(unidades(f.read()))
    servidor = socket.create_server(("127.0.0.1", args.porta))
    vez = erros = 0
    while (falta := fim - time.monotonic()) > 0:
        servidor.settimeout(falta)
        try:
            s, _ = servidor.accept()
        except TimeoutError:
            break
        vez += 1
        s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        s.settimeout(args.segundos)
        o = Oculos(s, args, saida, vez, liveview)
        try:
            o.atender()
        except (EOFError, ConnectionError, TimeoutError):
            print("the connection ended")
        except AssertionError as e:
            erros += 1
            print("NOT IN THE PROTOCOL:", e)
        o.abertos.clear()
        s.close()
        print(f"connection {vez}: from VTX, {o.quadros} frames, {o.inteiros} full, {o.bytes / 1e6:.1f} MB, {o.sinais} signals; "
              f"for LiveView, {o.mandadas} units")
    return 1 if erros else 0


if __name__ == "__main__":
    sys.exit(main())
