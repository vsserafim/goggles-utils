package br.eti.serafim.gogglesutils.pcsim

import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.DataInputStream
import java.io.IOException
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import kotlin.concurrent.thread

class TransmitterTest {
    private val quadros = List(3) { i -> ByteArray(100 + i) { i.toByte() } }
    private val host = InetAddress.getLoopbackAddress().hostAddress!!

    private fun comReceptor(atender: (Socket) -> Unit, acao: (Int) -> Unit) = ServerSocket(0, 1, InetAddress.getLoopbackAddress()).use { s ->
        val t = thread { runCatching { s.accept().use(atender) } }
        acao(s.localPort)
        t.join(5000)
    }

    @Test
    fun `greets, waits for the R and sends the frames in a loop at the right pace`() {
        val chegaram = ArrayList<Int>()
        var cumprimento = ByteArray(0)
        comReceptor({ c ->
            val e = DataInputStream(c.getInputStream())
            cumprimento = ByteArray(16).also(e::readFully)
            c.getOutputStream().write('R'.code)
            repeat(130) {
                val n = Integer.reverseBytes(e.readInt())
                e.readFully(ByteArray(n))
                chegaram.add(n)
            }
        }) { porta ->
            val segundos = ArrayList<TransmissionStats.Segundo>()
            assertThrows(IOException::class.java) { Transmitter(VideoGravado(quadros, 60), 60).transmitir(host, porta, { _, _ -> }, segundos::add) }
            assertTrue("got ${segundos.map { it.quadros }}", segundos.isNotEmpty() && segundos.all { it.quadros in 55..61 })
        }
        assertArrayEquals(PcSim.cumprimento(60), cumprimento)
        assertEquals(List(130) { 100 + it % 3 }, chegaram)
    }

    @Test
    fun `an answer that is not R becomes an error`() = comReceptor({ c ->
        c.getInputStream().readNBytes(16)
        c.getOutputStream().write('X'.code)
    }) { porta ->
        val e = assertThrows(Falha::class.java) { Transmitter(VideoGravado(quadros, 60), 60).transmitir(host, porta, { _, _ -> }, {}) }
        assertEquals("response outside the protocol: 88", e.message)
        assertEquals(R.string.pcsim_unexpected, e.texto.id)
        assertEquals(listOf('X'.code), e.texto.valores.toList())
    }

    @Test
    fun `a closed port says to open PC Sim`() {
        val porta = ServerSocket(0, 1, InetAddress.getLoopbackAddress()).use { it.localPort }
        val e = assertThrows(Falha::class.java) { Transmitter(VideoGravado(quadros, 60), 60).transmitir(host, porta, { _, _ -> }, {}) }
        assertEquals("the goggles refused the connection: open More > PC Sim on them", e.message)
        assertEquals(R.string.pcsim_refused, e.texto.id)
    }

    @Test
    fun `a reader that stops shows up as stuck, and the interruption releases it`() = comReceptor({ c ->
        c.getInputStream().readNBytes(16)
        c.getOutputStream().write('R'.code)
        Thread.sleep(4500)
    }) { porta ->
        val t = Transmitter(VideoGravado(List(1) { ByteArray(2_000_000) }, 60), 60)
        val envio = thread { runCatching { t.transmitir(host, porta, { _, _ -> }, {}) } }
        assertFalse(t.travou())
        Thread.sleep(3500)
        assertTrue(t.travou())
        t.interromper()
        envio.join(1000)
        assertFalse(envio.isAlive)
    }

    /** A transmission of [segundos], with a gap of [buracoNs] at [buracoEm] seconds. */
    private fun correr(segundos: Int, fps: Int = 60, buracoNs: Long = 0, buracoEm: Int = 0) = TransmissionStats(60, 0).also { m ->
        repeat(segundos * fps) { i -> m.saiu(1000, (i + 1) * 1_000_000_000L / fps + if (i >= fps * buracoEm) buracoNs else 0) }
    }

    @Test
    fun `the criterion asks for ten minutes in a row of good seconds`() {
        assertTrue(correr(602).cumpriu)
        assertFalse("nine minutes", correr(540).cumpriu)
        assertFalse("a 50 quadros", correr(602, fps = 50).cumpriu)
        assertFalse("a gap in the middle", correr(602, buracoNs = 300_000_000, buracoEm = 300).cumpriu)
        assertTrue("a gap at the start and ten minutes after it", correr(604, buracoNs = 300_000_000).cumpriu)
    }
}
