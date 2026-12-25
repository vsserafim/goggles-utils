#!/usr/bin/env python3
"""Simulated recordings of Visor's analog DVR, to test the conversion without the goggles.

Each picture is a field, 640 x 240 at 59.94 per second or 640 x 288 at 50, in HEVC, with the mark that the
recorder puts in an SEI, as described in the README of Visor-Mods/dvr-decoder. The failures of the signal are
in the files: repeats, black, cuts, the parity that changes without a cut, lost marks and pictures that last
more than one field. It shows that the app agrees with that description, and not how the real recorder
behaves.

    python testing/fake_dvr.py generate FOLDER             the five, a few seconds long
    python testing/fake_dvr.py generate FOLDER --long 60   and one more, of 60 s, for the speed and the limit
    goggles-utils-cli dvr FOLDER/VISR_0002_UNPROCESSED.mp4 --marks
    python testing/fake_dvr.py compare A.mp4 B.mp4         exits with 0 if the pictures are the same

Needs ffmpeg with libx265 in the PATH.
"""

import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

UUID = bytes.fromhex("a896e984e1f1d6e59b9c78c1a76d69af")
LARGURA = 640
NTSC, PAL = (240, "60000/1001", 60000, 1001), (288, "50", 50, 1)
FEITA_EM = "2026-01-01T12:00:00Z"


class Imagem:
    """A picture of the recording: the frame of the scene it comes from, the lines it has, the mark and how long it lasts."""

    def __init__(self, cena, linhas, marca, dura=1):
        self.cena, self.linhas, self.marca, self.dura = cena, linhas, marca, dura


def marca(linhas, tipo, campo, epoca=1):
    return f"1{linhas}{tipo}{campo:08x}{epoca:08x}".encode()


def campos(n, primeira=0, comeco=0):
    return [Imagem(k, (primeira + k) % 2, marca((primeira + k) % 2, "n", 100 + k)) for k in range(comeco, comeco + n)]


def com_falhas():
    """The notice at the start and, with good fields in between, each failure that the mark reports."""
    aviso = [Imagem(None, 0, marca("x", "i", 0, 0)) for _ in range(60)]
    v = campos(180)
    for k in (20, 40, 41):  # one repeat over a lost field, and two over two
        antes = v[k - 1]
        v[k] = Imagem(antes.cena, antes.linhas, marca(antes.linhas, "r", 100 + k - 1))
    for k in (60, 61, 62):
        v[k] = Imagem(None, 0, marca("x", "b", 100 + k))
    v[70].marca = None  # a lost mark
    v[80].dura, v[90].dura = 3, 2
    depois = campos(80, 0, 183)  # three fields fewer: the parity repeats at the cut
    for i in depois[40:]:        # and here it changes with the count going on
        i.linhas ^= 1
        i.marca = marca(i.linhas, "n", 100 + i.cena)
    outra = [Imagem(300 + k, k % 2, marca(k % 2, "n", k, 2)) for k in range(41)]  # the decoder started over
    return aviso + v + depois + outra


def sem_marcas():
    v = campos(180, 1)
    for i in v:
        i.marca = None
    return v


def cena(altura, taxa, quadros):
    """Full frames in motion, which the fields come from."""
    r = subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", f"testsrc2=s={LARGURA}x{2 * altura}:r={taxa}",
                        "-vf", "noise=alls=5:allf=t:all_seed=7,format=yuv420p", "-frames:v", str(quadros), "-f", "rawvideo", "-"],
                       stdout=subprocess.PIPE, check=True)
    return r.stdout


def campo(quadros, altura, imagem):
    """The even or the odd lines of the frame, in each plane."""
    y, c = LARGURA * altura, LARGURA // 2 * altura // 2
    if imagem.cena is None:
        return bytes([16]) * y + bytes([128]) * 2 * c
    inteiro = 2 * (y + 2 * c)
    fora, em = [], imagem.cena * inteiro
    for largura, linhas in ((LARGURA, altura), (LARGURA // 2, altura // 2), (LARGURA // 2, altura // 2)):
        for k in range(imagem.linhas, 2 * linhas, 2):
            fora.append(quadros[em + k * largura:em + (k + 1) * largura])
        em += 2 * linhas * largura
    return b"".join(fora)


def nals(video):
    i = video.find(b"\x00\x00\x01")
    while i >= 0:
        j = video.find(b"\x00\x00\x01", i + 3)
        yield video[i + 3:len(video) if j < 0 else j].rstrip(b"\x00")
        i = j


def por_marcas(video, imagens):
    """The SEI of the mark goes before the first slice of each picture."""
    fora, k = [], 0
    for n in nals(video):
        if (n[0] >> 1) & 63 < 32 and n[2] & 0x80:
            if imagens[k].marca:
                fora.append(bytes([0x4E, 0x01, 5, 35]) + UUID + imagens[k].marca + b"\x80")
            k += 1
        fora.append(n)
    if k != len(imagens):
        sys.exit(f"x265 gave {k} pictures, and not {len(imagens)}")
    return b"".join(b"\x00\x00\x00\x01" + n for n in fora)


def gravar(caminho, imagens, sistema=NTSC, data=FEITA_EM):
    altura, taxa, escala, passo = sistema
    quadros = cena(altura, taxa, 1 + max(i.cena or 0 for i in imagens))
    # The HEVC goes to a file, and the fields go in one by one: a long recording does not fit in memory.
    cru = caminho + ".hevc"
    x265 = subprocess.Popen(["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", f"{LARGURA}x{altura}",
                             "-framerate", taxa, "-i", "-", "-vf", "setsar=1/2", "-c:v", "libx265", "-preset", "ultrafast", "-crf", "14",
                             "-x265-params", "bframes=0:keyint=60:min-keyint=60:log-level=none:colorprim=smpte170m:transfer=smpte170m:"
                             "colormatrix=smpte170m:range=limited", "-f", "hevc", "-y", cru],
                            stdin=subprocess.PIPE)
    for i in imagens:
        x265.stdin.write(campo(quadros, altura, i))
    x265.stdin.close()
    if x265.wait():
        sys.exit(f"x265 failed on {caminho}")
    with open(cru, "rb") as f:
        hevc = f.read()
    os.remove(cru)
    # A picture that lasts more than one field delays all the ones after it.
    antes = "".join(f"+{i.dura - 1}*gt(N\\,{k})" for k, i in enumerate(imagens) if i.dura > 1)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "hevc", "-framerate", taxa, "-i", "-", "-c", "copy", "-tag:v", "hvc1",
                    "-bsf:v", f"setts=ts=(N{antes})*{passo}/{escala}/TB:duration={passo}/{escala}/TB",
                    "-video_track_timescale", str(escala)] + (["-metadata", f"creation_time={data}"] if data else []) + [caminho],
                   input=por_marcas(hevc, imagens), check=True)
    print(f"{caminho}: {len(imagens)} pictures", flush=True)


def gerar(pasta, longa):
    os.makedirs(pasta, exist_ok=True)
    todas = [(campos(180), NTSC, FEITA_EM), (com_falhas(), NTSC, FEITA_EM), (sem_marcas(), NTSC, None),
             (campos(151, 1), PAL, FEITA_EM), ([Imagem(None, 0, marca("x", "i", 0, 0))] * 60, NTSC, FEITA_EM)]
    if longa:
        v = campos(int(longa * 60000 / 1001))
        for i in v:
            i.cena %= 600  # the scene repeats every 10 s, with the right parity, to fit in memory
        todas.append((v, NTSC, FEITA_EM))
    with ThreadPoolExecutor(3) as fila:
        for _ in fila.map(lambda x: gravar(os.path.join(pasta, f"VISR_{x[0]:04d}_UNPROCESSED.mp4"), *x[1]), enumerate(todas, 1)):
            pass


def resumos(caminho):
    r = subprocess.run(["ffmpeg", "-v", "error", "-i", caminho, "-map", "0:v:0", "-fps_mode", "passthrough", "-pix_fmt", "yuv420p",
                        "-f", "framemd5", "-"], stdout=subprocess.PIPE, check=True, text=True).stdout
    return [linha.split(",")[-1].strip() for linha in r.splitlines() if not linha.startswith("#")]


def comparar(a, b):
    x, y = resumos(a), resumos(b)
    diferentes = [k for k, (p, q) in enumerate(zip(x, y)) if p != q]
    igual = len(x) == len(y) and not diferentes and x
    print(f"{len(x)} and {len(y)} pictures, " + ("all the same" if igual else f"{len(diferentes)} different, starting at {diferentes[:1]}"))
    return 0 if igual else 1


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    s = p.add_subparsers(dest="o_que", required=True)
    g = s.add_parser("generate", help="writes the simulated recordings")
    g.add_argument("pasta", metavar="FOLDER")
    g.add_argument("--long", dest="longa", type=float, default=0, metavar="SECONDS", help="one more recording, this long")
    c = s.add_parser("compare", help="exits with 0 if the pictures of the two videos are the same")
    c.add_argument("a", metavar="A.mp4")
    c.add_argument("b", metavar="B.mp4")
    a = p.parse_args()
    return comparar(a.a, a.b) if a.o_que == "compare" else gerar(a.pasta, a.longa)


if __name__ == "__main__":
    sys.exit(main())
