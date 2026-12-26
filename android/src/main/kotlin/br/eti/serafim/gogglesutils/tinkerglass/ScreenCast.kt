package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.IOException
import java.nio.ByteBuffer
import kotlin.random.Random

/** What Screen Cast says, of what matters here. */
internal sealed interface FromScreenCast {
    /** [session] is the number that went in [ScreenCast.hello]. */
    class Info(val version: Int, val session: Int) : FromScreenCast

    /** One access unit, in Annex B. */
    class Video(val unit: ByteArray) : FromScreenCast

    /** Every second, with how many units did not fit through USB in it. */
    class Stats(val dropped: Int) : FromScreenCast

    class Done(val reason: String) : FromScreenCast

    companion object {
        /** The record in [b], from [from] to [to], or null if it is none of these. */
        fun parse(b: ByteArray, from: Int, to: Int): FromScreenCast? {
            val size = to - from
            if (size < 4) return null
            val numbers = ByteBuffer.wrap(b, from, size).slice()
            val tag = String(b, from, 4, Charsets.ISO_8859_1)
            return when {
                tag == "INFO" && size >= 28 -> Info(numbers.getInt(4), numbers.getInt(8))
                // The time and the sequence come before the video.
                tag == "FRAM" && size > 16 -> Video(b.copyOfRange(from + 16, to))
                tag == "STAT" && size >= 56 -> Stats(numbers.getInt(24))
                tag == "DONE" -> Done(String(b, from + 4, size - 4))
                else -> null
            }
        }
    }
}

/**
 * The LiveView source on Tinkerglass, the Screen Cast mod, over a channel of [link]. It is the H.264 that the goggles
 * already encode for the phone app, with the OSD, without going through their network or depending on the sharing being
 * on.
 *
 * The channel carries records with a four-letter tag and numbers from the highest byte to the lowest. This side
 * introduces itself with a HELO, the mod answers with an INFO, sends a FRAM for each access unit and a STAT per second,
 * and says in a DONE why it ended. It was written from this description, at version 5 of the protocol, without any code
 * from Screen Cast, which is AGPL.
 */
class ScreenCast(
    private val link: Link, private val log: (String) -> Unit, private val onVideo: (ByteArray) -> Unit, private val onConnected: () -> Unit,
    private val onOpen: () -> Unit = {},
) {
    private val session = Random.nextInt()
    private val records = RecordSplitter(MAX_RECORD)
    private var info: FromScreenCast.Info? = null
    private var done: String? = null
    private var heardNs = 0L
    private var units = 0L
    private var seconds = 0L
    private var dropped = 0L

    /** Opens Screen Cast and hands out its video until [stopped], or until it fails, always with an exception. */
    fun run(stopped: () -> Boolean) {
        link.greet(stopped)
        onConnected()
        log("Tinkerglass ${link.tinkerglass} answered, opening Screen Cast")
        try {
            link.open(MOD, stopped, ::received)
            link.send(hello(session))
            if (!link.waitFor(ANSWER_MS, stopped) { info != null || done != null }) throw Link.notIntroduced(MOD)
            info?.let { if (it.version != PROTOCOL) throw Link.wrongProtocol(MOD, it.version, PROTOCOL) }
            log("Screen Cast is open")
            onOpen()
            var patientUntil: Long? = System.nanoTime() + NO_PICTURE_MS * 1_000_000L
            while (!stopped()) {
                done?.let { throw over(it) }
                link.pump(Link.PUMP_MS)
                if (patientUntil != null && System.nanoTime() - patientUntil > 0) {
                    if (units == 0L) log("Screen Cast is open, and has sent no picture so far")
                    patientUntil = null
                }
                if (System.nanoTime() - heardNs > Link.MOD_SILENT_MS * 1_000_000L) throw Link.silence()
            }
        } catch (e: ChannelClosed) {
            throw over(done ?: e.reason)
        } finally {
            if (units > 0) log("$units pictures received, and $dropped did not fit through USB")
            sayGoodbye()
        }
    }

    /** Whether it is worth trying again depends on whether it has worked: it would open on the goggles at every attempt. */
    private fun over(reason: String): IOException {
        if (reason == CLOSED) return ClosedOnGoggles(UiText(R.string.screencast_closed, ingles = "Screen Cast was closed on the goggles"))
        val text = UiText(R.string.screencast_stopped, reason, ingles = "Screen Cast stopped on the goggles: $reason")
        return if (units > 0) LinkDropped(text) else Refused(text)
    }

    /** Without this, Screen Cast would go on until it noticed that nobody is there. */
    private fun sayGoodbye() {
        if (info == null || done != null) return
        try {
            link.send(QUIT)
            link.waitFor(GOODBYE_MS, { false }) { done != null }
        } catch (_: IOException) {
            // The channel closed, or the cable went away.
        }
    }

    private fun received(bytes: ByteArray) {
        heardNs = System.nanoTime()
        val valid = records.add(bytes) { b, from, to ->
            val m = FromScreenCast.parse(b, from, to)
            if (m is FromScreenCast.Info && m.session == session) info = m
            // What comes before is from another session.
            if (info != null) when (m) {
                is FromScreenCast.Video -> {
                    units++
                    onVideo(wholePicture(m.unit))
                }
                // Those of the first second count what was dropped while waiting for a full picture to start from.
                is FromScreenCast.Stats -> if (seconds++ > 0) dropped += m.dropped
                is FromScreenCast.Done -> done = m.reason
                else -> Unit
            }
        }
        if (!valid) throw Link.outsideTheProtocol(MOD)
    }

    internal companion object {
        /** The deadline is long because it may first have to end a transmission over the network. */
        val MOD = Mod("screencast", "", "Screen Cast", readyMs = 30_000)
        const val PROTOCOL = 5
        private const val MAX_RECORD = 16 shl 20
        private const val ANSWER_MS = 5_000
        private const val GOODBYE_MS = 1_000
        /** Once it is open, the picture takes less than a second. After this, it may not come. */
        const val NO_PICTURE_MS = 3_000
        private const val CLOSED = "the bridge was stopped"

        private fun record(tag: String, vararg numbers: Int): ByteArray {
            val b = ByteBuffer.allocate(4 + 4 * numbers.size).put(tag.toByteArray(Charsets.ISO_8859_1))
            numbers.forEach(b::putInt)
            return RecordSplitter.record(b.array())
        }

        /** The 1 is the H.264 of LiveView, in the size and at the rate of the goggles: the last two have to be zero. */
        fun hello(session: Int) = record("HELO", PROTOCOL, session, 1, 0, 0)

        val QUIT = record("QUIT")

        private val DELIMITER = byteArrayOf(0, 0, 0, 1, 9, 0xf0.toByte())

        /**
         * [unit] with an access unit delimiter after it, and none before. The rest of the app cuts the stream into
         * pictures, and one is only whole when the next one begins: without this, each picture would wait for the next.
         */
        fun wholePicture(unit: ByteArray): ByteArray {
            val from = if (startsWithDelimiter(unit)) DELIMITER.size else 0
            val picture = ByteArray(unit.size - from + DELIMITER.size)
            unit.copyInto(picture, 0, from)
            DELIMITER.copyInto(picture, unit.size - from)
            return picture
        }

        private fun startsWithDelimiter(b: ByteArray) =
            b.size > DELIMITER.size && (0..3).all { b[it] == DELIMITER[it] } && b[4].toInt() and 0x1f == 9
    }
}
