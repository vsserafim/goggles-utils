package main

import (
	"encoding/binary"
	"io"
	"net"
	"os"
	"syscall"
	"time"
)

// --- The Tinkerglass link --------------------------------------------------------------------
//
// With an address in TINKERGLASS, the goggles also show the two interfaces of the control link, and what goes through
// each one is carried to fake_tinkerglass.py, on the computer: it is the one that knows the protocols. This program is in
// a network namespace of its own, for the network of the goggles, and cannot reach the computer: a second one, started
// with "carry", is in that of Android and does it. The two talk through a socket in the file system, which goes from one
// namespace to the other.

const transportador = pasta + "carry.sock"

// carregar takes each connection from the other program to the address on the computer.
func carregar(endereco string) {
	os.Remove(transportador)
	ouvido, err := net.Listen("unix", transportador)
	exigir(err)
	anotar("carrying the Tinkerglass link to %s", endereco)
	for {
		c, err := ouvido.Accept()
		exigir(err)
		go func() {
			defer c.Close()
			d, err := net.DialTimeout("tcp", endereco, 2*time.Second)
			if err != nil {
				anotar("link: %v", err)
				return
			}
			defer d.Close()
			go func() {
				io.Copy(d, c)
				d.Close()
			}()
			io.Copy(c, d)
		}()
	}
}

// link serves one of the interfaces. Every handshake is a new conversation, as if the goggles had just been found: the
// USB does not tell when the app stops using the interface.
func link(qual int, saida, entrada int) {
	var conversa net.Conn
	b := make([]byte, 129*512) // the largest frame, and up to the end of its last packet
	for {
		n, err := syscall.Read(saida, b)
		if err != nil {
			anotar("link %d: %v", qual, err)
			time.Sleep(50 * time.Millisecond)
			continue
		}
		if n < 8 || b[0] != 'T' || int(binary.LittleEndian.Uint32(b[4:])) != n-8 {
			anotar("link %d: a transfer of %d bytes is not one frame", qual, n)
			continue
		}
		if b[2] == 0 && n > 8 && b[8] == 0x0a {
			anotar("link %d: handshake", qual)
			if conversa != nil {
				conversa.Close()
			}
			if conversa, err = net.Dial("unix", transportador); err != nil {
				anotar("link %d: %v", qual, err)
				conversa = nil
			} else {
				go doTinkerglass(qual, conversa, entrada)
			}
		}
		if conversa != nil {
			conversa.Write(b[:n])
		}
	}
}

// doTinkerglass sends each frame in one transfer, closed by an empty packet if it fills the last one.
func doTinkerglass(qual int, c net.Conn, entrada int) {
	defer c.Close()
	q := make([]byte, 8+65536)
	for {
		if _, err := io.ReadFull(c, q[:8]); err != nil {
			anotar("link %d: the conversation ended", qual)
			return
		}
		n := 8 + int(binary.LittleEndian.Uint32(q[4:]))
		if q[0] != 'T' || n > len(q) {
			anotar("link %d: this is not the header of a frame: %x", qual, q[:8])
			return
		}
		if _, err := io.ReadFull(c, q[8:n]); err != nil {
			return
		}
		if _, err := syscall.Write(entrada, q[:n]); err != nil {
			anotar("link %d, sending: %v", qual, err)
			return
		}
		if n%512 == 0 {
			syscall.Write(entrada, nil)
		}
	}
}
