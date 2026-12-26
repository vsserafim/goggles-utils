package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.pcsim.Fluxo
import br.eti.serafim.gogglesutils.pcsim.FrameSource
import br.eti.serafim.gogglesutils.pcsim.PcSim
import br.eti.serafim.gogglesutils.pcsim.TransmissionStats
import br.eti.serafim.gogglesutils.semInterrupcao
import java.io.IOException
import kotlin.concurrent.thread

/** What PC Display says, of what matters here. The times are in microseconds, each one in the clock of its side. */
internal sealed interface FromPcDisplay {
    class Info(val version: Int, val width: Int, val height: Int) : FromPcDisplay

    /** The answer to [PcDisplay.configure]: zero is ready. */
    class Configured(val status: Int) : FromPcDisplay

    /** The answer to [PcDisplay.ping], with the time that went in it. */
    class Pong(val sentUs: Long, val gogglesUs: Long) : FromPcDisplay

    /** A frame that reached the screen: when it was sent, when it showed and how many have been lost so far. */
    class Shown(val sentUs: Long, val gogglesUs: Long, val decodeUs: Int, val lost: Int) : FromPcDisplay

    class Line(val text: String) : FromPcDisplay

    companion object {
        /** The message in [b], from [from] to [to], or null if it is none of these. */
        fun parse(b: ByteArray, from: Int, to: Int): FromPcDisplay? {
            var message: FromPcDisplay? = null
            val envelope = ProtoReader(b, from, to)
            while (envelope.next()) {
                val m = envelope.inside()
                message = when (envelope.field) {
                    32 -> { var text = ""; while (m.next()) if (m.field == 1) text = m.text; Line(text) }
                    57 -> m.numbers().let { Pong(it[1], it[2]) }
                    58 -> m.numbers().let { Shown(it[1], it[3], it[4].toInt(), it[7].toInt()) }
                    59 -> m.numbers().let { Info(it[1].toInt(), it[2].toInt(), it[3].toInt()) }
                    66 -> m.numbers().let { Configured(it[2].toInt()) }
                    else -> message
                }
            }
            return message
        }

        /** The numeric fields, by their number: those that did not come are zero. */
        private fun ProtoReader.numbers() = LongArray(8).also { while (next()) if (field in it.indices) it[field] = number }
    }
}

/**
 * Sends the video of [FrameSource] to PC Display, the Tinkerglass mod that shows a computer screen, over a channel of
 * [link]: records with the video from here and the times from there.
 *
 * It was written from docs/protocol/bridge.md of eyepiece-pc, at version 4 of the protocol, without any code from it or
 * from PC Display, which are AGPL. Only the messages in use are here.
 */
class PcDisplay(private val link: Link, private val log: (String) -> Unit) {
    private val records = RecordSplitter(MAX_RECORD)
    private val stats = DisplayStats()
    private var info: FromPcDisplay.Info? = null
    private var configured: FromPcDisplay.Configured? = null
    private var lines = 0
    @Volatile private var heardNs = 0L
    @Volatile private var failure: IOException? = null
    @Volatile private var ending = false

    /**
     * Opens PC Display and sends the video at [fps] frames per second until [stopped], or until it fails, always with an
     * exception. [onConnected] receives the measurements of the stretch and its stream, and [onSecond], each second of
     * them, with what the goggles did with it.
     */
    fun transmit(
        source: FrameSource, fps: Int, stopped: () -> Boolean,
        onConnected: (TransmissionStats, Fluxo) -> Unit, onSecond: (TransmissionStats.Segundo, UiText) -> Unit,
    ) {
        link.greet(stopped)
        log("Tinkerglass ${link.tinkerglass}")
        try {
            link.open(MOD, stopped, ::received)
            agree(stopped)
        } catch (e: ChannelClosed) {
            throw closed()
        }
        val reader = thread(name = "from PC Display") { read() }
        try {
            source.abrir().use { send(it, fps, stopped, onConnected, onSecond) }
        } finally {
            ending = true
            semInterrupcao(reader::join)
            log("the goggles showed ${stats.shown} frames and lost ${stats.lost}")
        }
    }

    private fun agree(stopped: () -> Boolean) {
        link.send(ping(nowUs()))
        if (!link.waitFor(ANSWER_MS, stopped) { info != null }) throw Link.notIntroduced(MOD)
        val theirs = info!!
        if (theirs.version != PROTOCOL) throw Link.wrongProtocol(MOD, theirs.version, PROTOCOL)
        if (theirs.width != PcSim.LARGURA || theirs.height != PcSim.ALTURA) {
            throw Refused(UiText(
                R.string.pcdisplay_size, theirs.width, theirs.height, PcSim.LARGURA, PcSim.ALTURA,
                ingles = "PC Display asks for ${theirs.width} x ${theirs.height} images, and VTX only sends ${PcSim.LARGURA} x ${PcSim.ALTURA}",
            ))
        }
        link.send(configure(1))
        if (!link.waitFor(ANSWER_MS, stopped) { configured != null }) {
            throw Refused(UiText(R.string.pcdisplay_not_confirmed, ingles = "PC Display did not confirm the video"))
        }
        val status = configured!!.status
        if (status != 0) throw Refused(UiText(R.string.pcdisplay_refused, status, ingles = "PC Display refused the video (status $status)"))
    }

    /** With the cable slow, it waits here, and the source draws less: no frame is lost on this side. */
    private fun send(
        stream: Fluxo, fps: Int, stopped: () -> Boolean,
        onConnected: (TransmissionStats, Fluxo) -> Unit, onSecond: (TransmissionStats.Segundo, UiText) -> Unit,
    ) {
        val sent = TransmissionStats(fps, System.nanoTime())
        onConnected(sent, stream)
        stats.take(nowUs())
        // The signal tells the goggles that this side is still here, and sets the clocks right.
        var nextPingUs = 0L
        while (!stopped()) {
            val unit = stream.proximo()
            failure?.let { throw it }
            val now = nowUs()
            if (now >= nextPingUs) {
                link.send(ping(now))
                nextPingUs = now + 1_000_000
            }
            val record = video(nowUs(), decodesAlone(unit), unit)
            link.send(record)
            sent.saiu(record.size, System.nanoTime())?.let { onSecond(it, stats.take(nowUs())) }
        }
    }

    /** In a thread of its own, from the video on. At the end, it gives the goggles their menu back. */
    private fun read() {
        try {
            while (!ending) {
                link.pump(Link.PUMP_MS)
                if (System.nanoTime() - heardNs > Link.MOD_SILENT_MS * 1_000_000L) throw Link.silence()
            }
        } catch (e: ChannelClosed) {
            failure = closed()
        } catch (e: IOException) {
            failure = e
        }
        if (failure != null) return
        // Without this, PC Display would only give up after five seconds of silence.
        try {
            link.send(end())
            link.waitFor(GOODBYE_MS, { false }) { false }
        } catch (_: IOException) {
            // The channel closed, as asked, or the cable went away.
        }
    }

    private fun closed() = ClosedOnGoggles(UiText(R.string.pcdisplay_closed, ingles = "PC Display was closed on the goggles"))

    private fun received(bytes: ByteArray) {
        heardNs = System.nanoTime()
        val valid = records.add(bytes) { b, from, to ->
            when (val m = FromPcDisplay.parse(b, from, to)) {
                is FromPcDisplay.Info -> info = m
                is FromPcDisplay.Configured -> configured = m
                is FromPcDisplay.Pong -> stats.pong(m, nowUs())
                is FromPcDisplay.Shown -> stats.shown(m)
                is FromPcDisplay.Line -> if (lines++ < MAX_LINES) log("PC Display: ${m.text}")
                null -> Unit
            }
        }
        if (!valid) throw Link.outsideTheProtocol(MOD)
    }

    internal companion object {
        /** The -1 is the PC Display of a single session: it ends with it, and the goggles go back to their menu. */
        val MOD = Mod("pcdisplay", "-1", "PC Display", readyMs = 15_000)
        const val PROTOCOL = 4
        private const val MAX_RECORD = 4 shl 20
        private const val ANSWER_MS = 5_000
        private const val GOODBYE_MS = 1_000
        private const val MAX_LINES = 20

        fun nowUs() = System.nanoTime() / 1000

        fun ping(nowUs: Long) = RecordSplitter.record(ProtoWriter().message(51, ProtoWriter().number(1, nowUs)).toByteArray())

        /**
         * With nothing inside: H.264, a single image for both eyes and in the whole frame, which are the zeros of each
         * field.
         */
        fun configure(id: Int) = RecordSplitter.record(ProtoWriter().text(1, "$id").message(65, ProtoWriter()).toByteArray())

        fun end() = RecordSplitter.record(ProtoWriter().message(52, ProtoWriter().number(1, 2)).toByteArray())

        fun video(nowUs: Long, decodesAlone: Boolean, unit: ByteArray): ByteArray {
            val v = ProtoWriter().number(1, nowUs).number(3, if (decodesAlone) 1 else 0).bytes(4, unit)
            return RecordSplitter.record(ProtoWriter().message(50, v).toByteArray())
        }

        /** Whether the first slice of [unit], in Annex B, is that of an IDR. */
        fun decodesAlone(unit: ByteArray): Boolean {
            for (i in 0 until unit.size - 3) {
                if (unit[i].toInt() != 0 || unit[i + 1].toInt() != 0 || unit[i + 2].toInt() != 1) continue
                val type = unit[i + 3].toInt() and 0x1f
                if (type in 1..5) return type == 5
            }
            return false
        }
    }
}
