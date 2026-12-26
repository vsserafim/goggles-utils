package br.eti.serafim.gogglesutils.pcsim

import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable
import java.util.concurrent.locks.LockSupport

/** Where the video comes from. Each connection to the goggles opens a new [Fluxo]. */
interface FrameSource : Closeable {
    fun abrir(): Fluxo
}

/** The frames of one connection, at the pace of the source. The first one decodes on its own. Single-threaded. */
interface Fluxo : Closeable {
    /** Waits for the time of the next frame and returns its access unit, in Annex B. */
    fun proximo(): ByteArray

    /**
     * What the source measured since the last call, for the screen and for the diagnostics; null if it measures
     * nothing.
     */
    fun segundo(): UiText? = null

    /** The same, every minute, and only for the diagnostics. */
    fun minuto(): String = ""
}

/** The grid of [fps] frames per second. When more than one period late, it starts over: no bursts. */
class Compasso(fps: Int) {
    private val periodo = 1_000_000_000L / fps
    private var vez = System.nanoTime() + periodo

    /** How long until the turn of this frame; zero or less, if it has come. */
    val faltaNs: Long get() = vez - System.nanoTime()

    /** Moves on to the next turn, counted from this one or, if this one went out too late, from now. */
    fun avancar() {
        val agora = System.nanoTime()
        vez = periodo + if (agora - vez > periodo) agora else vez
    }
}

/** The [quadros] of a recorded video, in a loop. */
class VideoGravado(private val quadros: List<ByteArray>, private val fps: Int) : FrameSource {
    override fun abrir() = object : Fluxo {
        private val compasso = Compasso(fps)
        private var n = 0

        override fun proximo(): ByteArray {
            while (true) {
                val falta = compasso.faltaNs
                if (falta <= 0) break
                LockSupport.parkNanos(falta)
            }
            compasso.avancar()
            return quadros[n++ % quadros.size]
        }

        override fun close() = Unit
    }

    override fun close() = Unit
}
