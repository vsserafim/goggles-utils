package br.eti.serafim.gogglesutils.cable

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import java.nio.ByteBuffer
import java.nio.ByteOrder

private val MAC_OCULOS = byteArrayOf(2, 0, 0, 0, 0, 2)
private val MAC_DAQUI = byteArrayOf(2, 0, 0, 0, 0, 1)
private val DAQUI = byteArrayOf(192.toByte(), 168.toByte(), 60, 1)
private val OCULOS = byteArrayOf(192.toByte(), 168.toByte(), 60, 2)

/** The goggles at the other end of the cable: they answer control and ARP, and keep the frames that arrive. */
private class CaboFalso(private val respondeArp: Boolean = true) : CablePipe {
    val chegaram = ArrayList<ByteArray>()
    val controles = ArrayList<Int>()
    val aEntregar = ArrayDeque<ByteArray>()
    private val controle = ArrayDeque<ByteArray>()
    var fechado = false

    override fun mandarControle(mensagem: ByteArray) {
        val m = ByteBuffer.wrap(mensagem).order(ByteOrder.LITTLE_ENDIAN)
        val tipo = m.getInt(0)
        controles.add(tipo)
        if (tipo == 3) return
        val r = ByteBuffer.allocate(52).order(ByteOrder.LITTLE_ENDIAN)
        r.putInt(tipo or (1 shl 31)).putInt(52).putInt(m.getInt(8)).putInt(0)
        if (tipo == 2) r.putInt(1).putInt(0).putInt(1).putInt(0).putInt(1).putInt(0x4000)
        if (tipo == 4) r.putInt(6).putInt(16).put(MAC_DAQUI)
        controle.add(r.array())
    }

    override fun lerControle(destino: ByteArray): Int = controle.removeFirstOrNull()?.let { it.copyInto(destino); it.size } ?: 0

    override fun escrever(b: ByteArray, n: Int) = Rndis.cadaQuadro(b, n) { de, t ->
        val q = b.copyOfRange(de, de + t)
        chegaram.add(q)
        if (respondeArp && q[13].toInt() == 6 && q[21].toInt() == 1) aEntregar.add(arp(2, MAC_DAQUI))
    }

    override fun ler(destino: ByteArray, prazoMs: Int): Int {
        val q = aEntregar.removeFirstOrNull() ?: return 0.also { Thread.sleep(1) }
        q.copyInto(destino, Rndis.CABECALHO)
        Rndis.cabecalho(destino, q.size)
        return Rndis.CABECALHO + q.size
    }

    override fun close() { fechado = true }

    fun arp(operacao: Int, para: ByteArray) = para + MAC_OCULOS + byteArrayOf(8, 6, 0, 1, 8, 0, 6, 4, 0, operacao.toByte()) +
        MAC_OCULOS + OCULOS + MAC_DAQUI + DAQUI
}

class NetworkLinkTest {
    private fun ip(de: ByteArray, para: ByteArray) = ByteArray(40).also { it[0] = 0x45; de.copyInto(it, 12); para.copyInto(it, 16) }

    private fun mandar(e: NetworkLink, pacote: ByteArray) =
        e.mandarIp(ByteArray(2048).also { pacote.copyInto(it, NetworkLink.LUGAR_DO_IP) }, pacote.size)

    @Test
    fun `opens, finds the goggles and sends the IP with the right addresses`() {
        val cabo = CaboFalso()
        val dito = ArrayList<String>()
        val e = NetworkLink(cabo, dito::add).apply { abrir() }
        assertEquals("goggles network open: up to 1 packets and 16384 bytes per transfer", dito.first())
        // Once found, the goggles hear the address of this side, which they may not know yet.
        assertEquals(2, cabo.chegaram.last()[21].toInt())
        cabo.chegaram.clear()
        val p = ip(DAQUI, OCULOS)
        mandar(e, p)
        assertArrayEquals(MAC_OCULOS + MAC_DAQUI + byteArrayOf(8, 0) + p, cabo.chegaram.single())
    }

    @Test
    fun `only what is between this device and the goggles goes through`() {
        val cabo = CaboFalso()
        val e = NetworkLink(cabo).apply { abrir() }
        cabo.chegaram.clear()
        mandar(e, ip(DAQUI, byteArrayOf(8, 8, 8, 8)))
        assertTrue(cabo.chegaram.isEmpty())

        val entregues = ArrayList<ByteArray>()
        val ethernet = MAC_DAQUI + MAC_OCULOS + byteArrayOf(8, 0)
        for (p in listOf(ip(OCULOS, DAQUI), ip(OCULOS, byteArrayOf(10, 0, 0, 1)), ip(byteArrayOf(10, 0, 0, 1), DAQUI))) {
            cabo.aEntregar.add(ethernet + p)
            e.receber { b, de, n -> entregues.add(b.copyOfRange(de, de + n)) }
        }
        assertArrayEquals(ip(OCULOS, DAQUI), entregues.single())
    }

    @Test
    fun `answers the ARP of the goggles`() {
        val cabo = CaboFalso()
        val e = NetworkLink(cabo).apply { abrir() }
        cabo.chegaram.clear()
        cabo.aEntregar.add(cabo.arp(1, ByteArray(6) { -1 }))
        e.receber { _, _, _ -> }
        val r = cabo.chegaram.single()
        assertArrayEquals(MAC_OCULOS + MAC_DAQUI + byteArrayOf(8, 6, 0, 1, 8, 0, 6, 4, 0, 2) + MAC_DAQUI + DAQUI + MAC_OCULOS + OCULOS, r)
    }

    @Test
    fun `with no answer to the ARP, the cable is gone`() {
        assertThrows(CaboCaiu::class.java) { NetworkLink(CaboFalso(respondeArp = false)).abrir() }
    }

    @Test
    fun `stopping in the middle of the search does not wait for the deadline`() {
        val comeco = System.nanoTime()
        NetworkLink(CaboFalso(respondeArp = false)).abrir { true }
        assertTrue(System.nanoTime() - comeco < 2_000_000_000L)
    }

    @Test
    fun `closing ends the RNDIS and the cable, and nothing else goes out after that`() {
        val cabo = CaboFalso()
        val e = NetworkLink(cabo).apply { abrir() }
        cabo.chegaram.clear()
        e.close()
        assertEquals(3, cabo.controles.last())
        assertTrue(cabo.fechado)
        mandar(e, ip(DAQUI, OCULOS))
        assertTrue(cabo.chegaram.isEmpty())
    }
}
