package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.cable.CaboCaiu
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.nio.ByteBuffer
import java.util.concurrent.LinkedBlockingDeque
import java.util.concurrent.TimeUnit

internal fun bytes(hex: String) = hex.filterNot(Char::isWhitespace).chunked(2).map { it.toInt(16).toByte() }.toByteArray()
internal fun hex(b: ByteArray) = b.joinToString("") { "%02x".format(it) }

/** The goggles' side of the link, with PC Display and Screen Cast, in what the tests change of them. */
internal class SimulatedTinkerglass(
    private val protocol: Int = Link.PROTOCOL,
    private val greets: Boolean = true,
    /** The answer to the start of a mod; zero is that it started. */
    private val startCode: Int = 0,
    private val modProtocol: Int? = null,
    /** PC Display is closed by whoever wears the goggles at this frame. */
    private val closesAtFrame: Int = -1,
    /** The pictures of Screen Cast, all at once after its INFO. */
    private val units: List<ByteArray> = emptyList(),
    /** Why Screen Cast ends after its pictures; null for not ending. */
    private val ends: String? = null,
    /** The USB reads bring at most this many bytes. */
    private val readSize: Int = LinkPipe.READ_SIZE,
) : LinkPipe {
    private val toApp = LinkedBlockingDeque<ByteArray>()
    private val frames = FrameSplitter()
    private val records = RecordSplitter(16 shl 20)
    private var mod = ""
    private var lost = 0

    /** What the app asked for, in order. */
    val asked = ArrayList<String>()
    /** The sizes of the frames that the app sent. */
    val sizes = ArrayList<Int>()
    /** The video that PC Display got: whether each unit was marked as an IDR, and the unit. */
    val video = ArrayList<Pair<Boolean, ByteArray>>()
    @Volatile var closed = false
    @Volatile var unplugged = false

    @Synchronized
    override fun write(bytes: ByteArray, size: Int) {
        if (unplugged) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "unplugged"))
        sizes += size
        frames.add(bytes, size)
        while (true) {
            val f = frames.next() ?: break
            if (f.channel == 0) request(ProtoReader(f.bytes)) else fromMod(f)
        }
    }

    override fun read(into: ByteArray, timeoutMs: Int): Int {
        if (unplugged) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "unplugged"))
        val b = toApp.pollFirst(timeoutMs.toLong(), TimeUnit.MILLISECONDS) ?: return 0
        val n = minOf(b.size, readSize)
        b.copyInto(into, 0, 0, n)
        if (n < b.size) toApp.putFirst(b.copyOfRange(n, b.size))
        return n
    }

    override fun close() { closed = true }

    fun send(channel: Int, content: ByteArray) {
        for (piece in content.asList().chunked(FrameSplitter.MAX_PAYLOAD)) {
            val b = ByteArray(FrameSplitter.HEADER) + piece.toByteArray()
            FrameSplitter.writeHeader(b, channel, piece.size)
            toApp.put(b)
        }
    }

    private fun control(field: Int, body: ProtoWriter) = send(0, ProtoWriter().message(field, body).toByteArray())

    private fun respond(id: Long, code: Int, fill: ProtoWriter.() -> Unit = {}) =
        control(2, ProtoWriter().number(1, id).number(2, code.toLong()).apply(fill))

    private fun closeChannel(reason: String) = control(3, ProtoWriter().message(7, ProtoWriter().number(1, CHANNEL).text(2, reason)))

    private fun request(m: ProtoReader) {
        m.next()
        if (m.field == 1) {
            asked += "hello"
            if (greets) control(1, ProtoWriter().number(1, protocol.toLong()).text(2, "0.5.0"))
            return
        }
        val r = m.inside()
        r.next()
        val id = r.number
        r.next()
        val body = r.inside()
        body.next()
        when (r.field) {
            2 -> {
                mod = body.text
                asked += "start $mod"
                if (startCode == 0) respond(id, 0) { message(4, ProtoWriter().number(1, 4321)) }
                else respond(id, startCode) { text(3, "no app") }
            }
            37 -> {
                asked += "open the channel"
                respond(id, 0) { message(20, ProtoWriter().number(1, CHANNEL)) }
            }
            38 -> asked += "close the channel"
        }
    }

    private fun fromMod(f: FrameSplitter.Frame) {
        check(f.channel == CHANNEL.toInt())
        check(records.add(f.bytes) { b, from, to -> if (mod == "pcdisplay") toPcDisplay(ProtoReader(b, from, to)) else toScreenCast(b, from, to) })
    }

    private fun fromPcDisplay(field: Int, body: ProtoWriter) =
        send(CHANNEL.toInt(), RecordSplitter.record(ProtoWriter().message(field, body).toByteArray()))

    private fun toPcDisplay(m: ProtoReader) {
        while (m.next()) {
            val body = m.inside()
            when (m.field) {
                50 -> {
                    var time = 0L
                    var idr = false
                    while (body.next()) when (body.field) {
                        1 -> time = body.number
                        3 -> idr = body.int == 1
                        4 -> video += idr to body.text.toByteArray()
                    }
                    if (video.size == closesAtFrame) return closeChannel("closed")
                    if (video.size == 5) lost = 2
                    val frame = ProtoWriter().number(1, time).number(3, time + CLOCK + 10_000).number(4, 2_500).number(7, lost.toLong())
                    fromPcDisplay(58, frame)
                }
                51 -> {
                    if (asked.last() != "signal") asked += "signal"
                    if (video.isEmpty()) {
                        val version = (modProtocol ?: PcDisplay.PROTOCOL).toLong()
                        fromPcDisplay(59, ProtoWriter().number(1, version).number(2, 1920).number(3, 1080))
                    }
                    body.next()
                    fromPcDisplay(57, ProtoWriter().number(1, body.number).number(2, body.number + CLOCK))
                }
                52 -> {
                    asked += "end"
                    closeChannel("done")
                }
                65 -> {
                    asked += "configure"
                    fromPcDisplay(66, ProtoWriter())
                }
            }
        }
    }

    private fun fromScreenCast(tag: String, vararg parts: ByteArray) =
        send(CHANNEL.toInt(), RecordSplitter.record(tag.toByteArray(), *parts))

    private fun toScreenCast(b: ByteArray, from: Int, to: Int) {
        val numbers = ByteBuffer.wrap(b, from, to - from).slice()
        when (String(b, from, 4)) {
            "HELO" -> {
                asked += "HELO"
                fromScreenCast("FRAM", ByteArray(12), units.firstOrNull() ?: ByteArray(1)) // left over from another session
                val session = numbers.getInt(8)
                val info = ByteBuffer.allocate(28).putInt(modProtocol ?: ScreenCast.PROTOCOL).putInt(session)
                fromScreenCast("INFO", info.array())
                units.forEach { fromScreenCast("FRAM", ByteArray(12), it) }
                fromScreenCast("STAT", ByteArray(52))
                ends?.let { fromScreenCast("DONE", it.toByteArray()) }
            }
            "QUIT" -> {
                asked += "QUIT"
                fromScreenCast("DONE", "asked to".toByteArray())
                closeChannel("done")
            }
        }
    }

    companion object {
        const val CHANNEL = 3L
        /** How far ahead the clock of the goggles is, in microseconds. */
        const val CLOCK = 4_000_000L
    }
}
