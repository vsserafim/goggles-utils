#!/usr/bin/env python3
"""The simulated goggles, from RNDIS down, to test the app on the emulator.

Plays the part of the cable and of the goggles: answers the RNDIS control messages, and takes the Ethernet
frames to a Linux TAP interface, with the 192.168.60.2 of the goggles. The TCP and the ARP on the other side
are those of Linux, and PC Sim is the simulated receiver of testing/pcsimtx.py. It runs in WSL, as root,
because of the TAP:

    wsl -u root -- python3 testing/fake_goggles.py --seconds 620

The debug app gets here through the emulator, with the extra fake_goggles=10.0.2.2:9160 (README).
Killing this program and starting it again is unplugging and plugging the cable. The protocol with the app is
a type byte, 0 for control and 1 for bulk, the size in big-endian uint32 and the message.
"""

import argparse
import fcntl
import os
import socket
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pcsimtx  # noqa: E402

CONTROLE, BULK = 0, 1
MAC_DO_APARELHO = bytes.fromhex("020000000001")
MAC_DOS_OCULOS = "02:00:00:00:00:02"


def criar_tap(nome="vtx0"):
    """A TAP with the address of the goggles, which goes away with the program."""
    tap = os.open("/dev/net/tun", os.O_RDWR)
    fcntl.ioctl(tap, 0x400454CA, struct.pack("16sH", nome.encode(), 0x0002 | 0x1000))  # TAP, without a header
    for comando in ("ip link set %s address %s" % (nome, MAC_DOS_OCULOS),
                    "ip addr add 192.168.60.2/30 dev %s" % nome, "ip link set %s up" % nome):
        subprocess.run(comando.split(), check=True)
    return tap


def responder(m):
    """The answer of the goggles to an RNDIS control message, or None for the one that ends the session."""
    tipo, _, pedido = struct.unpack_from("<III", m)
    corpo = {2: struct.pack("<9I", 1, 0, 1, 0, 1, 0x4000, 0, 0, 0),
             4: struct.pack("<II", 6, 16) + MAC_DO_APARELHO, 5: b""}.get(tipo)
    if corpo is None:
        return None
    return struct.pack("<IIII", tipo | 0x80000000, 16 + len(corpo), pedido, 0) + corpo


def ler_tudo(c, n):
    b = bytearray()
    while len(b) < n:
        d = c.recv(n - len(b))
        if not d:
            raise EOFError
        b += d
    return bytes(b)


class Cabo:
    """The connection of the app, one at a time, and the TAP."""

    def __init__(self, tap):
        self._tap, self._conexao, self._trava = tap, None, threading.Lock()

    def _mandar(self, tipo, m):
        with self._trava:
            if self._conexao:
                try:
                    self._conexao.sendall(struct.pack(">BI", tipo, len(m)) + m)
                except OSError:
                    self._conexao = None

    def da_tap(self):
        while True:
            q = os.read(self._tap, 2048)
            self._mandar(BULK, struct.pack("<11I", 1, 44 + len(q), 36, len(q), *[0] * 7) + q)

    def atender(self, conexao):
        self._conexao = conexao
        try:
            while True:
                tipo, n = struct.unpack(">BI", ler_tudo(conexao, 5))
                m = ler_tudo(conexao, n)
                if tipo == CONTROLE:
                    r = responder(m)
                    if r:
                        self._mandar(CONTROLE, r)
                else:
                    de, tamanho = struct.unpack_from("<II", m, 8)
                    os.write(self._tap, m[8 + de:8 + de + tamanho])
        except (EOFError, OSError):
            pass
        finally:
            conexao.close()


def pc_sim(saida, segundos):
    """The simulated receiver, one connection after the other, with the summary of each."""
    servidor = socket.create_server(("192.168.60.2", pcsimtx.PORTA_PCSIM))
    while True:
        r = pcsimtx.receber(servidor, saida, segundos, avisar=lambda m: print(m, flush=True))
        print("%s  PC Sim: %d frames in %.1f s, %.2f frames/s, %.1f Mb/s" % (
            time.strftime("%H:%M:%S"), r["quadros"], r["duracao_s"], r["quadros"] / r["duracao_s"],
            r["bytes"] * 8e-6 / r["duracao_s"]), flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", dest="porta", metavar="PORT", type=int, default=9160, help="where it waits for the app (9160)")
    ap.add_argument("--output", dest="saida", metavar="FILE", help="writes the H.264 that arrived, the last connection over the previous ones")
    ap.add_argument("--seconds", dest="segundos", metavar="S", type=float, help="closes each PC Sim connection after this long")
    args = ap.parse_args()
    cabo = Cabo(criar_tap())
    threading.Thread(target=cabo.da_tap, daemon=True).start()
    threading.Thread(target=pc_sim, args=(args.saida, args.segundos), daemon=True).start()
    servidor = socket.create_server(("0.0.0.0", args.porta))
    print("simulated goggles on port %d" % args.porta, flush=True)
    while True:
        conexao, _ = servidor.accept()
        conexao.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        print("%s  cable plugged in" % time.strftime("%H:%M:%S"), flush=True)
        cabo.atender(conexao)
        print("%s  cable unplugged" % time.strftime("%H:%M:%S"), flush=True)


if __name__ == "__main__":
    main()
