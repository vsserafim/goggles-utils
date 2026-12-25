#!/usr/bin/env python3
"""The simulated goggles of LiveView: they send an H.264 video over the protocol of the real ones, to test without them.

Serves over UDP, like port 9003 of the goggles: confirms the 48-byte handshake, sends the video in
units cut into pieces of up to 1400 bytes, and counts the acknowledgements. It shows that the app agrees with
what is known of the protocol, from the receivers of knpuma, and not how the real goggles behave.

    python testing/fake_liveview.py generate video.h264 --seconds 20
    python testing/fake_liveview.py send video.h264
    goggles-utils-cli liveview --source dji@127.0.0.1:9003 --output received.h264 --seconds 25
    python testing/fake_liveview.py --selftest

send has the failures that the app has to recover from: --drop N drops one datagram in every N, --shuffle
sends the pieces of each unit out of order and repeated, and --pause AT:S goes quiet at AT seconds of video
for S seconds, and only comes back with a new handshake. --no-video confirms the session and sends nothing,
like the goggles with sharing turned off.
"""

import argparse
import random
import select
import socket
import struct
import subprocess
import sys
import time

PORTA = 9003
PARTE = 1400
MAX_PARTES = 127
AUD = b"\x00\x00\x00\x01\x09"


def xor(m):
    r = 0
    for b in m[:7]:
        r ^= b
    return r


def mensagem(sessao, tipo, sequencia, corpo):
    m = bytearray(struct.pack("<HHHBB", (8 + len(corpo)) | 0x8000, sessao, sequencia & 0xFFFF, tipo, 0) + corpo)
    m[7] = xor(m)
    return bytes(m)


def unidades(video):
    """Cuts the video where there is an AUD; without AUDs, or in a picture that is too big, at the largest size that fits."""
    cortes, i = [0], video.find(AUD, 1)
    while i >= 0:
        cortes.append(i)
        i = video.find(AUD, i + 1)
    maior = PARTE * MAX_PARTES
    for a, b in zip(cortes, cortes[1:] + [len(video)]):
        for k in range(a, b, maior):
            yield video[k:min(b, k + maior)]


def datagramas(sessao, sequencia, unidade):
    partes = [unidade[k:k + PARTE] for k in range(0, len(unidade), PARTE)]
    for i, p in enumerate(partes):
        cabecalho = bytes(9) + bytes([len(partes) | (i & 1) << 7, i >> 1 & 0xFF, i >> 9 & 0xFF])
        yield mensagem(sessao, 2, sequencia + 8 * i, cabecalho + p)


class Oculos:
    def __init__(self, porta, endereco="127.0.0.1"):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        if hasattr(socket, "SIO_UDP_CONNRESET"):  # on Windows, an app that closed does not bring this one down
            self.s.ioctl(socket.SIO_UDP_CONNRESET, False)
        self.s.bind((endereco, porta))
        self.porta = self.s.getsockname()[1]
        self.cliente = self.sessao = None
        self.sessoes = self.recibos = 0

    def ouvir(self, ate):
        """Serves whatever arrives until the given instant, at least once. Returns whether another session started."""
        nova = False
        while True:
            if not select.select([self.s], [], [], max(0, ate - time.perf_counter()))[0]:
                return nova
            try:
                m, de = self.s.recvfrom(2048)
            except ConnectionError:
                continue
            if len(m) < 8 or m[7] != xor(m) or struct.unpack_from("<H", m)[0] != len(m) | 0x8000:
                raise ValueError("message not in the protocol: " + m.hex())
            sessao = struct.unpack_from("<H", m, 2)[0]
            if len(m) == 48:
                if sessao != self.sessao:
                    self.sessoes += 1
                    nova = True
                    print("%s  session %04x from %s:%d" % (time.strftime("%H:%M:%S"), sessao, *de), flush=True)
                self.cliente, self.sessao = de, sessao
                self.s.sendto(mensagem(sessao, 0, 0, b""), de)
            elif len(m) == 30 and m[6] == 4:
                self.recibos += sessao == self.sessao
            else:
                raise ValueError("unknown message: " + m.hex())

    def esperar_sessao(self):
        while not self.ouvir(time.perf_counter() + 0.2):
            pass


def mandar(args):
    with open(args.video, "rb") as f:
        lista = list(unidades(f.read()))
    o = Oculos(args.porta)
    sorte = random.Random(1)
    pausa_de, pausa_s = (float(x) for x in args.pausa.split(":")) if args.pausa else (None, 0)
    print("simulated goggles at 127.0.0.1:%d, with %d units" % (o.porta, len(lista)), flush=True)
    o.esperar_sessao()
    while args.sem_video:
        o.ouvir(time.perf_counter() + 1)
    sequencia, perdidos, mandados, n = 0xFF00, 0, 0, 0
    inicio = time.perf_counter()
    for volta in range(args.voltas):
        for u in lista:
            if pausa_de is not None and n / args.fps >= pausa_de:
                print("%s  quiet for %g s" % (time.strftime("%H:%M:%S"), pausa_s), flush=True)
                pausa_de, parou = None, time.perf_counter()
                while time.perf_counter() < parou + pausa_s:
                    time.sleep(0.05)  # does not even confirm what arrives
                velha = o.sessao
                while o.sessao == velha:
                    o.ouvir(time.perf_counter() + 0.1)
                inicio += time.perf_counter() - parou
            ds = list(datagramas(o.sessao, sequencia, u))
            sequencia = (sequencia + 8 * len(ds)) & 0xFFFF
            if args.trocar:
                ds += ds[:2]
                sorte.shuffle(ds)
            for d in ds:
                mandados += 1
                if args.perder and mandados % args.perder == 0:
                    perdidos += 1
                    continue
                o.s.sendto(d, o.cliente)
            n += 1
            o.ouvir(inicio + n / args.fps)
    o.ouvir(time.perf_counter() + 0.5)
    print("%d units, %d datagrams, %d dropped on purpose, %d acknowledgements, %d sessions" %
          (n, mandados, perdidos, o.recibos, o.sessoes), flush=True)


def gerar(args):
    """A video like that of the goggles: 1080p in four slices, with AUD and SPS/PPS; refreshed in strips, if asked."""
    x264 = "aud=1:slices=4:bframes=0:repeat-headers=1:keyint=%d%s" % (args.fps, ":intra-refresh=1" if args.em_tiras else "")
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=size=1920x1080:rate=%d" % args.fps, "-t", str(args.segundos), "-c:v", "libx264", "-preset",
                    "veryfast", "-b:v", "20M", "-maxrate", "20M", "-bufsize", "2M", "-pix_fmt", "yuv420p", "-x264-params", x264,
                    "-f", "h264", args.video], check=True)
    print(args.video)


def autoteste():
    assert list(unidades(b"abc" + AUD + b"1" + AUD + b"2")) == [b"abc", AUD + b"1", AUD + b"2"]
    grande = bytes(PARTE * MAX_PARTES + 1)
    assert [len(u) for u in unidades(grande)] == [PARTE * MAX_PARTES, 1]
    ds = list(datagramas(0xDD3A, 0xFFF8, bytes(range(256)) * 11))
    assert [len(d) for d in ds] == [1420, 1420, 36] and all(d[7] == xor(d) for d in ds)
    assert [struct.unpack_from("<H", d, 4)[0] for d in ds] == [0xFFF8, 0, 8]
    assert [(d[17] & 0x7F, d[17] >> 7 | d[18] << 1) for d in ds] == [(3, 0), (3, 1), (3, 2)]
    assert b"".join(d[20:] for d in ds) == bytes(range(256)) * 11
    print("SELFTEST_OK")


def main():
    if sys.argv[1:] == ["--selftest"]:
        return autoteste()
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="acao", required=True)
    g = sub.add_parser("generate", help="creates a test video, with the ffmpeg in the PATH")
    g.add_argument("video")
    g.add_argument("--seconds", dest="segundos", metavar="S", type=float, default=20, help="length of the video (20)")
    g.add_argument("--fps", type=int, default=60, help="frames per second (60)")
    g.add_argument("--intra-refresh", dest="em_tiras", action="store_true", help="no IDR after the first picture, refreshing in strips")
    m = sub.add_parser("send", help="plays the part of the goggles")
    m.add_argument("video")
    m.add_argument("--port", dest="porta", metavar="PORT", type=int, default=PORTA, help="where it listens (%d)" % PORTA)
    m.add_argument("--fps", type=float, default=60, help="units per second (60)")
    m.add_argument("--loops", dest="voltas", metavar="N", type=int, default=1, help="sends the video this many times (1)")
    m.add_argument("--drop", dest="perder", metavar="N", type=int, help="drops one datagram in every N")
    m.add_argument("--shuffle", dest="trocar", action="store_true", help="pieces out of order and repeated")
    m.add_argument("--pause", dest="pausa", metavar="AT:S", help="goes quiet at AT seconds, for S seconds")
    m.add_argument("--no-video", dest="sem_video", action="store_true", help="confirms the session and sends nothing")
    args = ap.parse_args()
    {"generate": gerar, "send": mandar}[args.acao](args)


if __name__ == "__main__":
    main()
