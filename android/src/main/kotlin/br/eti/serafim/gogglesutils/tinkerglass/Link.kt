package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable
import java.io.IOException
import java.io.InterruptedIOException

/**
 * A mod on the goggles that talks to this device: what is started, what it receives on opening, its own name, which is
 * not translated, and how long it has to be ready.
 */
internal class Mod(val id: String, val argument: String, val name: String, val readyMs: Int)

/** The goggles closed the channel, with [reason] in their words; the mod that it belonged to knows what that means. */
internal class ChannelClosed(val reason: String) : IOException("the goggles closed the channel: $reason")

/**
 * The control link of Tinkerglass: what starts a mod on the goggles and opens a channel to it, over USB and without
 * going through the network. It is how VTX talks to PC Display ([PcDisplay]) and LiveView, to Screen Cast
 * ([ScreenCast]).
 *
 * The frames ([FrameSplitter]) carry protobuf messages on channel 0 and free bytes on the others. Here there is one mod
 * and one channel per connection. Nothing is read in the background: what comes is handled inside [pump], in the thread
 * that calls it, which is always the same one at a time; only [send] may come from another.
 *
 * It was written from the description of the protocol, without any code from Tinkerglass, which is AGPL:
 * contract/tinkerglass-control.proto, which the authors also release under the MIT license.
 *
 * [version] is that of this app, which the goggles log.
 */
class Link(private val pipe: LinkPipe, private val version: String) : Closeable {
    private class Answer(val code: Int, val text: String, val process: Long, val channel: Int)

    private val frames = FrameSplitter()
    private val input = ByteArray(LinkPipe.READ_SIZE)
    private val output = ByteArray(FrameSplitter.HEADER + FrameSplitter.MAX_PAYLOAD)
    private var protocol: Int? = null
    private var lastRequest = 0
    private var answer: Answer? = null
    private var onBytes: (ByteArray) -> Unit = {}
    @Volatile private var channel = 0

    /** The version of Tinkerglass, once it has answered. */
    var tinkerglass = ""
        private set

    /** Introduces this app and waits for the goggles to do the same. */
    fun greet(stopped: () -> Boolean) {
        val me = ProtoWriter().number(1, PC_PROGRAM).number(2, PROTOCOL.toLong()).text(3, "goggles-utils $version")
        write(0, ProtoWriter().message(1, me).toByteArray())
        if (!waitFor(GREETING_MS, stopped) { protocol != null }) {
            throw LinkDropped(UiText(R.string.link_silent, ingles = "Tinkerglass did not respond: is it running on the goggles?"))
        }
        val theirs = protocol!!
        if (theirs != PROTOCOL) {
            val old = if (theirs < PROTOCOL) "Tinkerglass" else APP
            throw Refused(UiText(
                R.string.link_protocol, "Tinkerglass $tinkerglass", theirs, PROTOCOL, old,
                ingles = "Tinkerglass $tinkerglass on the goggles speaks protocol $theirs, and Goggles Utils speaks $PROTOCOL: update $old",
            ))
        }
    }

    /** Starts [mod], in place of whatever is open on the goggles, and opens a channel to it, whose bytes go to [onBytes]. */
    internal fun open(mod: Mod, stopped: () -> Boolean, onBytes: (ByteArray) -> Unit) {
        this.onBytes = onBytes
        val start = ProtoWriter().text(1, mod.id)
        if (mod.argument.isNotEmpty()) start.text(2, mod.argument)
        start.number(3, 1).number(4, mod.readyMs.toLong())
        val started = ask(START, start, stopped)
        when (started.code) {
            OK -> Unit
            NOT_INSTALLED -> throw Refused(UiText(
                R.string.link_no_mod, mod.name, ingles = "the goggles do not have ${mod.name}: install it from the Tinkerglass page",
            ))
            NO_MENU -> throw LinkDropped(UiText(R.string.link_starting, ingles = "Tinkerglass has not finished starting on the goggles yet"))
            else -> throw notOpened(mod, started)
        }
        val opened = ask(OPEN_CHANNEL, ProtoWriter().text(1, mod.id).number(2, started.process), stopped)
        if (opened.code != OK || opened.channel == 0) throw notOpened(mod, opened)
    }

    private fun notOpened(mod: Mod, why: Answer) = Refused(UiText(
        R.string.link_not_opened, mod.name, why.text, ingles = "${mod.name} did not open on the goggles: ${why.text}",
    ))

    /** Sends [bytes] over the channel. If the goggles have closed it, they are lost, and [pump] is what tells. */
    fun send(bytes: ByteArray) {
        val to = channel
        if (to == 0) return
        var at = 0
        while (at < bytes.size) {
            var n = minOf(FrameSplitter.MAX_PAYLOAD, bytes.size - at)
            // A transfer that fills its last USB packet would need an empty one after it to show that it is over, and
            // Android does not promise to send it. One byte goes in the next frame instead.
            if ((FrameSplitter.HEADER + n) % USB_PACKET == 0) n--
            write(to, bytes, at, n)
            at += n
        }
    }

    @Synchronized
    private fun write(channel: Int, bytes: ByteArray, at: Int = 0, n: Int = bytes.size) {
        bytes.copyInto(output, FrameSplitter.HEADER, at, at + n)
        FrameSplitter.writeHeader(output, channel, n)
        pipe.write(output, FrameSplitter.HEADER + n)
    }

    /**
     * Handles what arrives in up to [timeoutMs]. When the goggles close the channel, it is [ChannelClosed], and the link
     * goes on; any other failure is the end of the link.
     */
    fun pump(timeoutMs: Int) {
        frames.add(input, pipe.read(input, timeoutMs))
        while (true) {
            val f = frames.next() ?: return
            if (f.channel == 0) fromTheGoggles(f.bytes) else if (f.channel == channel) onBytes(f.bytes)
        }
    }

    /** Pumps until [ready], and returns whether it was in time. Being asked to stop is an [InterruptedIOException]. */
    internal fun waitFor(ms: Int, stopped: () -> Boolean, ready: () -> Boolean): Boolean {
        val until = System.nanoTime() + ms * 1_000_000L
        while (!ready()) {
            if (stopped()) throw InterruptedIOException("asked to stop")
            val leftMs = (until - System.nanoTime()) / 1_000_000
            if (leftMs <= 0) return false
            pump(leftMs.coerceAtMost(PUMP_MS.toLong()).toInt())
        }
        return true
    }

    private fun ask(what: Int, body: ProtoWriter, stopped: () -> Boolean): Answer {
        answer = null
        request(what, body)
        // The goggles serve one request at a time, and starting a mod can take half a minute.
        if (!waitFor(REQUEST_MS, stopped) { answer != null }) {
            throw LinkDropped(UiText(R.string.link_stopped, ingles = "Tinkerglass stopped responding"))
        }
        return answer!!
    }

    private fun request(what: Int, body: ProtoWriter) =
        write(0, ProtoWriter().message(2, ProtoWriter().number(1, (++lastRequest).toLong()).message(what, body)).toByteArray())

    private fun fromTheGoggles(b: ByteArray) {
        val m = ProtoReader(b)
        while (m.next()) {
            when (m.field) {
                1 -> welcome(m.inside())
                // Until the goggles answer the greeting, what comes is left over from the previous connection.
                2 -> if (protocol != null) answered(m.inside())
                3 -> if (protocol != null) happened(m.inside())
            }
        }
    }

    private fun welcome(m: ProtoReader) {
        var theirs = 0
        while (m.next()) {
            if (m.field == 1) theirs = m.int
            if (m.field == 2) tinkerglass = m.text
        }
        protocol = theirs
    }

    private fun answered(m: ProtoReader) {
        var id = 0
        var code = 0
        var text = ""
        var process = 0L
        var opened = 0
        while (m.next()) {
            when (m.field) {
                1 -> id = m.int
                2 -> code = m.int
                3 -> text = m.text
                4, 20 -> {
                    val inside = m.inside()
                    val started = m.field == 4
                    while (inside.next()) if (inside.field == 1) if (started) process = inside.number else opened = inside.int
                }
            }
        }
        if (id != lastRequest) return
        // Right now: what the channel brings comes right behind.
        if (code == OK && opened != 0) channel = opened
        answer = Answer(code, text, process, opened)
    }

    private fun happened(m: ProtoReader) {
        while (m.next()) {
            val event = m.field
            if (event != CLOSING && event != CHANNEL_CLOSED) continue
            var which = 0
            var reason = ""
            val inside = m.inside()
            while (inside.next()) {
                if (event == CHANNEL_CLOSED && inside.field == 1) which = inside.int
                if (inside.field == (if (event == CLOSING) 1 else 2)) reason = inside.text
            }
            if (event == CLOSING) {
                throw LinkDropped(UiText(R.string.link_closed, reason, ingles = "Tinkerglass closed the connection: $reason"))
            }
            if (which == channel && which != 0) {
                channel = 0
                throw ChannelClosed(reason)
            }
        }
    }

    /** Closes the channel, if it is still open, and the pipe. */
    override fun close() {
        val c = channel
        channel = 0
        try {
            if (c != 0) request(CLOSE_CHANNEL, ProtoWriter().number(1, c.toLong()))
        } catch (_: Falha) {
            // The cable is gone, and the channel with it.
        } finally {
            pipe.close()
        }
    }

    internal companion object {
        /** That of Tinkerglass 0.5; both sides have to speak the same one. */
        const val PROTOCOL = 2
        const val APP = "Goggles Utils"
        const val PUMP_MS = 100
        private const val PC_PROGRAM = 2L
        private const val GREETING_MS = 3_000
        private const val REQUEST_MS = 40_000

        /** That of USB 2.0; those of USB 3 are twice as large, and what does not fill these does not fill those. */
        private const val USB_PACKET = 512

        private const val START = 2
        private const val OPEN_CHANNEL = 37
        private const val CLOSE_CHANNEL = 38

        private const val OK = 0
        private const val NOT_INSTALLED = 3
        private const val NO_MENU = 4

        private const val CLOSING = 3
        private const val CHANNEL_CLOSED = 7

        /** The goggles have not said anything for [MOD_SILENT_MS], and they speak every second. */
        fun silence() = LinkDropped(UiText(R.string.goggles_stopped, ingles = "the goggles stopped responding"))
        const val MOD_SILENT_MS = 5_000

        /** [mod] opened, but its first answer did not come. */
        fun notIntroduced(mod: Mod) = Refused(UiText(
            R.string.mod_not_introduced, mod.name, ingles = "${mod.name} opened, but did not introduce itself",
        ))

        fun wrongProtocol(mod: Mod, theirs: Int, ours: Int): Refused {
            val old = if (theirs < ours) mod.name else APP
            return Refused(UiText(
                R.string.link_protocol, mod.name, theirs, ours, old,
                ingles = "${mod.name} on the goggles speaks protocol $theirs, and Goggles Utils speaks $ours: update $old",
            ))
        }

        fun outsideTheProtocol(mod: Mod) = LinkDropped(UiText(
            R.string.mod_outside_protocol, mod.name, ingles = "${mod.name} answered outside the protocol",
        ))
    }
}
