package br.eti.serafim.gogglesutils.pcsim

import android.hardware.display.DisplayManager
import android.hardware.display.VirtualDisplay
import android.media.projection.MediaProjection
import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.IOException
import java.util.Locale

/**
 * The device screen live, whole and with the black bars that its proportions call for: Android scales it down and
 * centers it, upright or on its side. The capture lasts as long as the source, because each Android permission is
 * good for only one; the encoder belongs to each connection.
 *
 * Drawing, encoding and sending are on the same thread, the one that creates the source: with the cable stuck, it stops
 * drawing, and the image that goes out afterwards is the current one, and not the one from the queue.
 */
class LiveScreen(projecao: MediaProjection, private val fps: Int, tocavel: Boolean, private val destino: Destination) : FrameSource {
    private val pintor = FramePainter(PcSim.LARGURA, PcSim.ALTURA)
    private val espelho: VirtualDisplay? = projecao.createVirtualDisplay(
        "goggles-utils", PcSim.LARGURA, PcSim.ALTURA, DENSIDADE,
        // Android only lets the touchpad tap on a public display.
        DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR or (if (tocavel) DisplayManager.VIRTUAL_DISPLAY_FLAG_PUBLIC else 0),
        pintor.entrada, null, null,
    )

    init {
        Touchpad.espelho = if (tocavel) espelho?.display?.displayId ?: -1 else -1
    }

    override fun abrir(): Fluxo = AoVivo()

    override fun close() {
        Touchpad.espelho = -1
        espelho?.release()
        pintor.close()
    }

    private inner class AoVivo : Fluxo {
        private val codificador = ScreenEncoder(PcSim.LARGURA, PcSim.ALTURA, fps, BITS_POR_SEGUNDO, destino)
        private val compasso = Compasso(fps)
        private val noCodificador = ArrayDeque<Entrada>()
        private var ultimaSaidaNs = System.nanoTime()
        private val doSegundo = Atraso()
        private val doMinuto = Atraso()
        private var descrito = false

        init {
            try {
                pintor.mirar(codificador.entrada)
            } catch (e: IOException) {
                codificador.close()
                throw e
            }
        }

        override fun proximo(): ByteArray {
            while (true) {
                if (compasso.faltaNs <= 0) {
                    if (noCodificador.size < MAXIMO_NO_CODIFICADOR) desenhar()
                    compasso.avancar()
                }
                val q = codificador.tirar(maxOf(0, compasso.faltaNs / 1000))
                val agora = System.nanoTime()
                if (q != null) {
                    saiu(q, agora)
                    return q.bytes
                }
                if (agora - ultimaSaidaNs > PRAZO_DO_CODIFICADOR_NS) {
                    throw Falha(UiText(R.string.encoder_stopped, ingles = "the encoder stopped delivering frames"))
                }
            }
        }

        private fun desenhar() {
            val nova = pintor.puxar()
            val agora = System.nanoTime()
            pintor.pintar(Touchpad.ganho, Touchpad.cursorNosOculos, PcSimSettings.corDoCursor)
            if (Touchpad.procurando) Touchpad.viu(pintor.ler())
            pintor.entregar(agora)
            noCodificador.addLast(Entrada(agora / 1000, if (nova) pintor.imagemNs else null))
        }

        private fun saiu(q: ScreenEncoder.Quadro, agoraNs: Long) {
            ultimaSaidaNs = agoraNs
            // A frame that the encoder skipped leaves the queue with the next one.
            while (noCodificador.isNotEmpty() && noCodificador.first().horaUs <= q.horaUs) {
                val e = noCodificador.removeFirst()
                if (e.horaUs == q.horaUs && e.imagemNs != null) {
                    doSegundo.contar(agoraNs - e.imagemNs)
                    doMinuto.contar(agoraNs - e.imagemNs)
                }
            }
            if (!descrito) PcSimLog.anotar(codificador.descrever())
            descrito = true
        }

        override fun segundo() = doSegundo.tirar()
        override fun minuto() = doMinuto.tirar().ingles + ", ${codificador.idrs} IDR since the start"

        override fun close() {
            try {
                pintor.mirar(null)
            } finally {
                codificador.close()
            }
        }
    }

    /** A frame in the encoder: the time it went in and, if the image was new, the time that image was composed. */
    private class Entrada(val horaUs: Long, val imagemNs: Long?)

    private companion object {
        const val DENSIDADE = 320
        const val BITS_POR_SEGUNDO = 20_000_000
        const val MAXIMO_NO_CODIFICADOR = 3
        const val PRAZO_DO_CODIFICADOR_NS = 1_000_000_000L
    }
}

/** The new images that went out, and how long each one took from composed on the screen to ready in H.264. */
private class Atraso {
    private var desdeNs = System.nanoTime()
    private var imagens = 0
    private var somaNs = 0L
    private var piorNs = 0L

    fun contar(ns: Long) {
        imagens++
        somaNs += ns
        piorNs = maxOf(piorNs, ns)
    }

    /** In words, what was counted since the last call. */
    fun tirar(): UiText {
        val agora = System.nanoTime()
        val texto = if (imagens == 0) {
            UiText(R.string.stats_still, ingles = "still screen")
        } else {
            val medidas = arrayOf(imagens * 1e9 / (agora - desdeNs), somaNs / 1e6 / imagens, piorNs / 1e6)
            UiText(
                R.string.stats_images, *medidas,
                ingles = "%.0f new pictures/s, %.0f ms from the screen to H.264, worst %.0f ms".format(Locale.ROOT, *medidas),
            )
        }
        desdeNs = agora
        imagens = 0
        somaNs = 0
        piorNs = 0
        return texto
    }
}
