// The simulated goggles on the USB of the Android emulator, to test the whole app, from UsbCablePipe and UsbLinkPipe up.
//
// Runs inside the emulator, as root, and uses FunctionFS to make the USB device that the goggles show: an RNDIS
// card. Behind it, it answers ARP, and is the LiveView of port 9003, which sends an H.264, and the PC Sim of 9153,
// which records what arrives. What sets up the device, and plugs and unplugs the cable, is emulator.sh, next to
// this file. It shows that the app agrees with what is known of the goggles, and not how the real ones behave.
//
//	usb_goggles [video.h264]     the video, with one AUD per picture, like that of fake_liveview.py generate
//
// In the environment: FPS, pictures per second (30), and MIDSTREAM=1, which starts the session where the previous one
// stopped, and not at the IDR. With "off" in the file share, confirms the session and sends no video. With TINKERGLASS,
// they also have the link of Tinkerglass, which is in link.go.
package main

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"os"
	"os/exec"
	"strconv"
	"sync"
	"sync/atomic"
	"syscall"
	"time"
	"unsafe"
)

const (
	pasta            = "/data/local/tmp/usb_goggles/"
	pontos           = "/dev/usb-ffs/oculos/"
	parte            = 1400
	semSessao        = -1
	prazoCumprimento = 5 * time.Second
)

var (
	le, be      = binary.LittleEndian, binary.BigEndian
	macAparelho = []byte{2, 0x47, 0x33, 0, 0, 1}
	macOculos   = []byte{2, 0x47, 0x33, 0, 0, 2}

	trava     sync.Mutex
	respostas [][]byte // those of RNDIS, waiting for the device to fetch them

	quadros = make(chan []byte, 4000) // the Ethernet ones that go to the device
	tun     atomic.Int32              // the entry to the IP of Linux, or -1

	sessao    atomic.Int32 // that of LiveView, or semSessao
	sequencia = 0xff00     // near the end, so that it wraps around in the test
	unidades  [][]byte
	posicao   int
	recibos   int
	imagens   = 30
)

func anotar(f string, a ...any) {
	fmt.Printf(time.Now().Format("15:04:05.000 ")+f+"\n", a...)
}

func exigir(err error) {
	if err != nil {
		anotar("%v", err)
		os.Exit(1)
	}
}

func abrir(nome string) int {
	fd, err := syscall.Open(pontos+nome, syscall.O_RDWR, 0)
	exigir(err)
	return fd
}

// --- The USB device ------------------------------------------------------------------------

// The two interfaces of the goggles, control and data, at the full and high speeds. With Tinkerglass, there are also
// the two of its link, which are the same.
func descritores(comLink bool) []byte {
	pecas := uint32(5)
	if comLink {
		pecas += 6
	}
	uma := func(pacote uint16, intervalo byte) []byte {
		var b bytes.Buffer
		b.Write([]byte{9, 4, 0, 0, 1, 0xe0, 1, 3, 1})
		b.Write([]byte{7, 5, 0x81, 3, 8, 0, intervalo})
		b.Write([]byte{9, 4, 1, 0, 2, 0x0a, 0, 0, 1})
		b.Write([]byte{7, 5, 0x82, 2, byte(pacote), byte(pacote >> 8), 0})
		b.Write([]byte{7, 5, 0x01, 2, byte(pacote), byte(pacote >> 8), 0})
		for i := byte(2); comLink && i < 4; i++ {
			b.Write([]byte{9, 4, i, 0, 2, 0xff, 0x54, 1, 1})
			b.Write([]byte{7, 5, 0x81 + i, 2, byte(pacote), byte(pacote >> 8), 0})
			b.Write([]byte{7, 5, i, 2, byte(pacote), byte(pacote >> 8), 0})
		}
		return b.Bytes()
	}
	full, high := uma(64, 32), uma(512, 9)
	c := make([]byte, 20)
	le.PutUint32(c[0:], 3) // FUNCTIONFS_DESCRIPTORS_MAGIC_V2
	le.PutUint32(c[4:], uint32(len(c)+len(full)+len(high)))
	le.PutUint32(c[8:], 3) // there are those of full and those of high
	le.PutUint32(c[12:], pecas)
	le.PutUint32(c[16:], pecas)
	return append(append(c, full...), high...)
}

func textos() []byte {
	c := make([]byte, 16)
	t := append([]byte{9, 4}, []byte("RNDIS\x00")...)
	le.PutUint32(c[0:], 2) // FUNCTIONFS_STRINGS_MAGIC
	le.PutUint32(c[4:], uint32(len(c)+len(t)))
	le.PutUint32(c[8:], 1)
	le.PutUint32(c[12:], 1)
	return append(c, t...)
}

// --- RNDIS ---------------------------------------------------------------------------------

func comando(m []byte) {
	tipo, pedido := le.Uint32(m), le.Uint32(m[8:])
	anotar("RNDIS: command %d, of %d bytes", tipo, len(m))
	if tipo == 2 || tipo == 3 {
		// The network goes down with the RNDIS session, and what was waiting in it is lost.
		sessao.Store(semSessao)
		for len(quadros) > 0 {
			<-quadros
		}
	}
	resposta := func(tamanho int) []byte {
		b := make([]byte, tamanho)
		le.PutUint32(b[0:], tipo|0x80000000)
		le.PutUint32(b[4:], uint32(tamanho))
		le.PutUint32(b[8:], pedido)
		return b
	}
	var r []byte
	switch tipo {
	case 2: // open: one packet and 1580 bytes per transfer, like the real ones
		r = resposta(52)
		le.PutUint32(r[16:], 1)
		le.PutUint32(r[32:], 1)
		le.PutUint32(r[36:], 1580)
	case 4: // query: only for the Ethernet address
		r = resposta(30)
		le.PutUint32(r[16:], 6)
		le.PutUint32(r[20:], 16)
		copy(r[24:], macAparelho)
	case 5: // set the filter
		r = resposta(16)
	default:
		return
	}
	trava.Lock()
	respostas = append(respostas, r)
	trava.Unlock()
}

// controle serves endpoint 0: the RNDIS command that arrives, and the answer that the device comes to fetch.
func controle(ep0 int) {
	e := make([]byte, 12*4)
	for {
		n, err := syscall.Read(ep0, e)
		if err != nil {
			anotar("endpoint 0: %v", err)
			time.Sleep(100 * time.Millisecond)
			continue
		}
		for i := 0; i+12 <= n; i += 12 {
			ev := e[i : i+12]
			if ev[8] != 4 { // FUNCTIONFS_SETUP
				anotar("USB event %d", ev[8])
				continue
			}
			tamanho := int(le.Uint16(ev[6:]))
			if ev[0]&0x80 == 0 {
				b := make([]byte, tamanho)
				if k, _ := syscall.Read(ep0, b); ev[1] == 0 && k >= 12 {
					comando(b[:k])
				}
				continue
			}
			r := []byte{0}
			trava.Lock()
			if len(respostas) > 0 {
				r, respostas = respostas[0], respostas[1:]
			}
			trava.Unlock()
			syscall.Write(ep0, r[:min(len(r), tamanho)])
		}
	}
}

// aoAparelho wraps each Ethernet frame in an RNDIS packet and sends it.
func aoAparelho(entrada int) {
	for q := range quadros {
		t := make([]byte, 44+len(q))
		le.PutUint32(t[0:], 1)
		le.PutUint32(t[4:], uint32(len(t)))
		le.PutUint32(t[8:], 36)
		le.PutUint32(t[12:], uint32(len(q)))
		copy(t[44:], q)
		if len(t)%512 == 0 {
			t = append(t, 0) // without this, the transfer would not end
		}
		if _, err := syscall.Write(entrada, t); err != nil {
			anotar("sending: %v", err)
			time.Sleep(50 * time.Millisecond)
		}
	}
}

func doAparelho(t []byte) {
	if len(t) < 44 || le.Uint32(t) != 1 {
		anotar("strange transfer, of %d bytes", len(t))
		return
	}
	de := 8 + int(le.Uint32(t[8:]))
	ate := de + int(le.Uint32(t[12:]))
	if ate > len(t) || ate-de < 34 {
		anotar("RNDIS packet cut short")
		return
	}
	q := t[de:ate]
	switch be.Uint16(q[12:]) {
	case 0x806:
		anotar("ARP %d", q[21])
		if q[21] == 1 {
			quadros <- arp()
		}
	case 0x800:
		if q[23] == 17 && len(q) >= 42 {
			liveview(q[42:min(len(q), 34+int(be.Uint16(q[38:])))])
		} else if fd := tun.Load(); fd >= 0 {
			syscall.Write(int(fd), q[14:])
		}
	}
}

func arp() []byte {
	q := make([]byte, 42)
	copy(q, macAparelho)
	copy(q[6:], macOculos)
	copy(q[12:], []byte{8, 6, 0, 1, 8, 0, 6, 4, 0, 2})
	copy(q[22:], macOculos)
	copy(q[28:], []byte{192, 168, 60, 2})
	copy(q[32:], macAparelho)
	copy(q[38:], []byte{192, 168, 60, 1})
	return q
}

// --- LiveView ------------------------------------------------------------------------------

func liveview(m []byte) {
	if len(m) != 48 {
		if recibos++; recibos%500 == 1 {
			anotar("LiveView: %d acknowledgements", recibos)
		}
		return
	}
	nova := int32(le.Uint16(m[2:]))
	primeira := sessao.Swap(nova) != nova
	anotar("LiveView: handshake of session %04x", nova)
	quadros <- datagrama(mensagem(nova, nil, 0, 0))
	if primeira {
		go mandarVideo(nova)
	}
}

func mandarVideo(minha int32) {
	comeco := time.Now()
	for i := 0; len(unidades) > 0; i++ {
		time.Sleep(time.Until(comeco.Add(time.Duration(i) * time.Second / time.Duration(imagens))))
		if sessao.Load() != minha {
			return
		}
		if b, _ := os.ReadFile(pasta + "share"); bytes.HasPrefix(b, []byte("off")) {
			if i%100 == 0 {
				anotar("LiveView: sharing is turned off")
			}
			continue
		}
		if i == 0 && os.Getenv("MIDSTREAM") == "" {
			posicao = 0
		}
		u := unidades[posicao%len(unidades)]
		posicao++
		partes := (len(u) + parte - 1) / parte
		for p := 0; p < partes; p++ {
			c := make([]byte, 12)
			c[9] = byte(partes | (p&1)<<7)
			c[10] = byte(p >> 1)
			c[11] = byte(p >> 9)
			quadros <- datagrama(mensagem(minha, append(c, u[p*parte:min(len(u), (p+1)*parte)]...), 2, sequencia))
			sequencia = (sequencia + 8) & 0xffff
		}
	}
}

func mensagem(daSessao int32, corpo []byte, tipo byte, seq int) []byte {
	b := make([]byte, 8+len(corpo))
	le.PutUint16(b[0:], uint16(len(b)|0x8000))
	le.PutUint16(b[2:], uint16(daSessao))
	le.PutUint16(b[4:], uint16(seq))
	b[6] = tipo
	for _, v := range b[:7] {
		b[7] ^= v
	}
	copy(b[8:], corpo)
	return b
}

// datagrama is the UDP from port 9003 of the goggles to 12346 of the device, without the checksums, which the app does not check.
func datagrama(m []byte) []byte {
	q := make([]byte, 42+len(m))
	copy(q, macAparelho)
	copy(q[6:], macOculos)
	be.PutUint16(q[12:], 0x800)
	q[14] = 0x45
	be.PutUint16(q[16:], uint16(28+len(m)))
	be.PutUint16(q[20:], 0x4000)
	q[22], q[23] = 64, 17
	copy(q[26:], []byte{192, 168, 60, 2, 192, 168, 60, 1})
	be.PutUint16(q[34:], 9003)
	be.PutUint16(q[36:], 12346)
	be.PutUint16(q[38:], uint16(8+len(m)))
	copy(q[42:], m)
	return q
}

func lerVideo(nome string) {
	b, err := os.ReadFile(nome)
	exigir(err)
	aud := []byte{0, 0, 0, 1, 9}
	for len(b) > 0 {
		n := bytes.Index(b[1:], aud)
		if n < 0 {
			n = len(b) - 1
		}
		unidades = append(unidades, b[:n+1])
		b = b[n+1:]
	}
	anotar("LiveView: %d pictures, at %d per second", len(unidades), imagens)
}

// --- PC Sim --------------------------------------------------------------------------------

// rede gives the rest of the IP of the goggles to Linux, behind a TUN, in the network namespace of this program, which
// emulator.sh separates from Android with unshare. That is where PC Sim serves.
func rede() {
	fd, err := syscall.Open("/dev/tun", syscall.O_RDWR, 0)
	exigir(err)
	pedido := make([]byte, 40)
	copy(pedido, "oculos0")
	le.PutUint16(pedido[16:], 0x1001) // TUN, without a header
	if _, _, e := syscall.Syscall(syscall.SYS_IOCTL, uintptr(fd), 0x400454ca, uintptr(unsafe.Pointer(&pedido[0]))); e != 0 {
		exigir(e)
	}
	for _, c := range []string{"link set lo up", "addr add 192.168.60.2/30 dev oculos0", "link set oculos0 mtu 1500 up"} {
		if saida, err := exec.Command("/system/bin/sh", "-c", "ip "+c).CombinedOutput(); err != nil {
			anotar("ip %s: %v %s", c, err, saida)
		}
	}
	tun.Store(int32(fd))
	go func() {
		b := make([]byte, 2000)
		for {
			n, err := syscall.Read(fd, b)
			if err != nil {
				anotar("TUN: %v", err)
				time.Sleep(100 * time.Millisecond)
				continue
			}
			if b[0]>>4 != 4 {
				continue
			}
			q := make([]byte, 14+n)
			copy(q, macAparelho)
			copy(q[6:], macOculos)
			q[12], q[13] = 8, 0
			copy(q[14:], b[:n])
			quadros <- q
		}
	}()
	ouvido, err := net.Listen("tcp", "192.168.60.2:9153")
	exigir(err)
	for {
		c, err := ouvido.Accept()
		exigir(err)
		pcSim(c) // one at a time, like the real ones
	}
}

func pcSim(c net.Conn) {
	defer c.Close()
	b := make([]byte, 16)
	c.SetReadDeadline(time.Now().Add(prazoCumprimento))
	if _, err := io.ReadFull(c, b); err != nil {
		anotar("PC Sim: no handshake: %v", err)
		return
	}
	c.SetReadDeadline(time.Time{})
	anotar("PC Sim: handshake %s, %dx%d at %d frames/s", b[:4], le.Uint32(b[4:]), le.Uint32(b[8:]), le.Uint32(b[12:]))
	c.Write([]byte("R"))
	arquivo, err := os.Create(pasta + "pcsim-" + time.Now().Format("150405") + ".h264")
	exigir(err)
	defer arquivo.Close()
	total, soma, desde := 0, 0, time.Now()
	for {
		if _, err := io.ReadFull(c, b[:4]); err != nil {
			break
		}
		q := make([]byte, le.Uint32(b))
		if _, err := io.ReadFull(c, q); err != nil {
			break
		}
		arquivo.Write(q)
		total++
		soma += len(q)
		if total%300 == 0 {
			s := time.Since(desde).Seconds()
			anotar("PC Sim: %d frames, %.1f frames/s, %.1f Mb/s", total, 300/s, float64(soma)*8/s/1e6)
			soma, desde = 0, time.Now()
		}
	}
	anotar("PC Sim: the connection ended, with %d frames in %s", total, arquivo.Name())
}

func main() {
	if len(os.Args) == 3 && os.Args[1] == "carry" {
		carregar(os.Args[2])
	}
	comLink := os.Getenv("TINKERGLASS") != ""
	tun.Store(-1)
	sessao.Store(semSessao)
	if n, err := strconv.Atoi(os.Getenv("FPS")); err == nil && n > 0 {
		imagens = n
	}
	if len(os.Args) > 1 {
		lerVideo(os.Args[1])
	}
	ep0 := abrir("ep0")
	_, err := syscall.Write(ep0, descritores(comLink))
	exigir(err)
	_, err = syscall.Write(ep0, textos())
	exigir(err)
	entrada, saida := abrir("ep2"), abrir("ep3")
	if comLink {
		go link(1, abrir("ep5"), abrir("ep4"))
		go link(2, abrir("ep7"), abrir("ep6"))
	}
	go rede()
	go controle(ep0)
	go aoAparelho(entrada)
	anotar("ready") // emulator.sh waits for this word
	b := make([]byte, 16384)
	for {
		n, err := syscall.Read(saida, b)
		if err != nil {
			anotar("receiving: %v", err)
			time.Sleep(50 * time.Millisecond)
			continue
		}
		doAparelho(b[:n])
	}
}
