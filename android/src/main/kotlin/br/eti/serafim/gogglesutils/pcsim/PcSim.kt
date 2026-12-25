package br.eti.serafim.gogglesutils.pcsim

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The PC Sim protocol, the same as in `windows/visor.h`: the 16-byte greeting, the `R` back and, for each frame, the
 * size as a little-endian uint32 and one H.264 Annex B access unit.
 */
object PcSim {
    const val PORTA = 9153
    const val PRONTO = 'R'.code
    const val PRAZO_PRONTO_MS = 6_000

    const val LARGURA = 1920
    const val ALTURA = 1080

    fun cumprimento(fps: Int): ByteArray =
        ByteBuffer.allocate(16).order(ByteOrder.LITTLE_ENDIAN)
            .put("VMS2".toByteArray(Charsets.US_ASCII))
            .putInt(LARGURA).putInt(ALTURA).putInt(fps)
            .array()

    /** The packet of a frame: the size and the bytes together, to go out in a single write. */
    fun pacote(quadro: ByteArray): ByteArray =
        ByteBuffer.allocate(4 + quadro.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(quadro.size).put(quadro)
            .array()

    /** Cuts a whole Annex B stream into access units, by the AUD (NAL 9) that opens each one. */
    fun cortarQuadros(fluxo: ByteArray): List<ByteArray> {
        val inicios = ArrayList<Int>()
        var i = 0
        while (i + 3 < fluxo.size) {
            val abreAud = fluxo[i] == 0.toByte() && fluxo[i + 1] == 0.toByte() &&
                fluxo[i + 2] == 1.toByte() && (fluxo[i + 3].toInt() and 0x1f) == 9
            if (abreAud) {
                // The zero of a 4-byte start code goes with the unit that it opens.
                inicios.add(if (i > 0 && fluxo[i - 1] == 0.toByte()) i - 1 else i)
                i += 4
            } else {
                i++
            }
        }
        return inicios.mapIndexed { n, de -> fluxo.copyOfRange(de, inicios.getOrElse(n + 1) { fluxo.size }) }
    }
}
