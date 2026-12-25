package br.eti.serafim.gogglesutils.pcsim

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class PcSimTest {
    private fun hex(s: String) = s.replace(" ", "").chunked(2).map { it.toInt(16).toByte() }.toByteArray()

    @Test
    fun `greeting for 60 frames compatible with the one of VisorSim`() {
        assertArrayEquals(hex("564d5332 80070000 38040000 3c000000"), PcSim.cumprimento(60))
    }

    @Test
    fun `packet carries the size in little-endian at the front`() {
        assertArrayEquals(hex("03000000 aabbcc"), PcSim.pacote(hex("aabbcc")))
    }

    @Test
    fun `cuts at the AUD with a start code of 3 and of 4 bytes`() {
        val q1 = hex("00000001 0910 00000001 6764002a 00000001 68ee 000001 65888400000301")
        val q2 = hex("00000001 0930 000001 419a0000030007")
        val q3 = hex("000001 0930 000001 419b21")
        val quadros = PcSim.cortarQuadros(q1 + q2 + q3)
        assertEquals(3, quadros.size)
        assertArrayEquals(q1, quadros[0])
        assertArrayEquals(q2, quadros[1])
        assertArrayEquals(q3, quadros[2])
    }

    @Test
    fun `without an AUD there is no frame`() = assertEquals(0, PcSim.cortarQuadros(hex("000001 6511")).size)
}
