package br.eti.serafim.gogglesutils.cable

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class RndisTest {
    private fun hex(s: String) = s.replace(" ", "").chunked(2).map { it.toInt(16).toByte() }.toByteArray()

    @Test
    fun `messages equal to those of the macOS client`() {
        assertArrayEquals(hex("02000000 18000000 01000000 01000000 00000000 00400000"), Rndis.inicializar(1))
        assertArrayEquals(
            hex("05000000 20000000 02000000 0e010100 04000000 14000000 00000000 2f000000"), Rndis.ligarFiltro(2))
        assertArrayEquals(hex("03000000 0c000000 04000000"), Rndis.encerrar(4))
    }

    private val inicializado = hex(
        "02000080 34000000 01000000 00000000 01000000 00000000 01000000 00000000 01000000 00400000 02000000 00000000 00000000")

    @Test
    fun `reads the limits of the good answer`() =
        assertEquals(Rndis.Limites(1, 0x4000), Rndis.lerInicializado(inicializado, inicializado.size, 1))

    @Test
    fun `refuses an answer to another request, with an error or cut short`() {
        assertNull(Rndis.lerInicializado(inicializado, inicializado.size, 2))
        assertNull(Rndis.lerInicializado(inicializado, 20, 1))
        assertNull(Rndis.lerInicializado(inicializado.copyOf().also { it[12] = 1 }, inicializado.size, 1))
    }

    private fun pacote(dados: ByteArray) =
        ByteArray(Rndis.CABECALHO + dados.size).also {
            dados.copyInto(it, Rndis.CABECALHO)
            Rndis.cabecalho(it, dados.size)
        }

    private fun quadros(b: ByteArray, n: Int = b.size) =
        ArrayList<List<Byte>>().also { l -> Rndis.cadaQuadro(b, n) { de, t -> l.add(b.slice(de until de + t)) } }

    @Test
    fun `two frames in one transfer, with the padding byte at the end`() {
        val a = hex("0102030405")
        val b = hex("0a0b")
        assertEquals(listOf(a.toList(), b.toList()), quadros(pacote(a) + pacote(b) + ByteArray(1)))
    }

    @Test
    fun `false sizes do not read beyond what arrived`() {
        val bom = pacote(hex("01020304"))
        for (campo in listOf(4, 8, 12)) for (valor in listOf("ffffffff", "ffffff7f", "00000080", "00000000")) {
            val ruim = bom.copyOf().also { hex(valor).copyInto(it, campo) }
            assertTrue(quadros(ruim).all { it.size <= 4 })
        }
        assertTrue(quadros(bom, bom.size - 1).isEmpty())
    }
}
