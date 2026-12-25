package br.eti.serafim.gogglesutils.pcsim

import java.io.ByteArrayOutputStream

/**
 * Puts the H.264 of the device's encoder in the form that the goggles already accept from the Windows transmitter: an
 * AUD opens each frame, the SPS and the PPS go in every IDR, and the SEI and the filler are left out.
 */
class H264 {
    /** The SPS and the PPS in force, in Annex B. */
    var cabecalhos = ByteArray(0)
        private set

    /** How many IDRs have gone by. */
    var idrs = 0
        private set

    /** The access unit in [b], or null if it only brought the headers, which are kept for the IDRs. */
    fun arrumar(b: ByteArray): ByteArray? {
        val nals = cortar(b)
        val novos = nals.filter { tipo(b, it) == SPS || tipo(b, it) == PPS }
        if (novos.isNotEmpty()) cabecalhos = juntar(b, novos)
        val imagem = nals.filter { tipo(b, it) in FATIA..IDR }
        if (imagem.isEmpty()) return null
        val idr = imagem.any { tipo(b, it) == IDR }
        if (idr) idrs++
        return AUD + (if (idr) cabecalhos else ByteArray(0)) + juntar(b, imagem)
    }

    private fun tipo(b: ByteArray, nal: IntRange) = b[nal.first].toInt() and 0x1f

    private fun juntar(b: ByteArray, nals: List<IntRange>) = ByteArrayOutputStream(b.size + 16).also { s ->
        for (n in nals) {
            s.write(INICIO)
            s.write(b, n.first, n.last - n.first + 1)
        }
    }.toByteArray()

    /** Where each NAL is, without the start code or the zeros that follow the NAL. */
    private fun cortar(b: ByteArray): List<IntRange> {
        val nals = ArrayList<IntRange>()
        var de = -1
        fun fechar(fim: Int) {
            if (de < 0) return
            var f = fim
            while (f > de && b[f - 1] == ZERO) f--
            if (f > de) nals.add(de until f)
        }
        var i = 0
        while (i + 2 < b.size) {
            if (b[i] == ZERO && b[i + 1] == ZERO && b[i + 2] == UM) {
                fechar(i)
                de = i + 3
                i += 3
            } else {
                i++
            }
        }
        fechar(b.size)
        return nals
    }

    private companion object {
        const val ZERO: Byte = 0
        const val UM: Byte = 1
        const val FATIA = 1
        const val IDR = 5
        const val SPS = 7
        const val PPS = 8
        val INICIO = byteArrayOf(0, 0, 0, 1)
        val AUD = INICIO + byteArrayOf(9, 0xf0.toByte())
    }
}
