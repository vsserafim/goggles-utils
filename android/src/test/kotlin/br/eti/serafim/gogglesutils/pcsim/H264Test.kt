package br.eti.serafim.gogglesutils.pcsim

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class H264Test {
    private fun H264.arrumar(s: String) =
        arrumar(junto(s).chunked(2).map { it.toInt(16).toByte() }.toByteArray())?.joinToString("") { "%02x".format(it) }

    private fun junto(vararg s: String) = s.joinToString("").replace(" ", "")

    private val sps = "67 64 00 2a"
    private val pps = "68 ee 3c"
    private val aud = "00000001 09 f0"

    @Test
    fun `the headers are kept and go in every IDR`() {
        val h = H264()
        assertNull(h.arrumar("00000001 $sps 00000001 $pps"))
        repeat(2) {
            assertEquals(junto(aud, "00000001", sps, "00000001", pps, "00000001 65 88 84"), h.arrumar("00000001 65 88 84"))
        }
        assertEquals(junto(aud, "00000001 41 9a 02"), h.arrumar("000001 41 9a 02"))
        assertEquals(2, h.idrs)
    }

    @Test
    fun `the IDR that already brings headers does not repeat them, and the new ones take over`() {
        val h = H264()
        h.arrumar("00000001 $sps 00000001 $pps")
        val novos = junto("00000001 67 64 00 2b", "00000001", pps)
        assertEquals(junto(aud, novos, "00000001 65 01"), h.arrumar("$novos 00000001 65 01"))
        assertEquals(junto(aud, novos, "00000001 65 02"), h.arrumar("00000001 65 02"))
    }

    @Test
    fun `the AUD, the SEI and the filler of the encoder go out, and all the slices stay`() {
        assertEquals(
            junto(aud, "00000001 41 10 00 00 03 01", "00000001 41 20"),
            H264().arrumar("00000001 09 10 00000001 06 05 80 000001 41 10 00 00 03 01 00 00 00000001 41 20 00000001 0c ff ff 80"),
        )
    }
}
