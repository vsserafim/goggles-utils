package br.eti.serafim.gogglesutils.liveview

import java.io.IOException
import java.util.ArrayDeque

/**
 * The goggles side of the cable when they command the USB, after the captures of the
 * third-eye project: no video before an app registers, and a question every second.
 *
 * @param units H.264 units to send, in order; the stream goes silent when they end.
 * @param unitsPerSecond pace of the stream, or null to send as fast as it is read.
 * @param ignoredRegistrations how many registrations get no answer, as if lost.
 */
class SimulatedAccessory(
    units: Sequence<ByteArray>,
    private val unitsPerSecond: Int? = null,
    private var ignoredRegistrations: Int = 0,
) : AccessoryPipe {
    /** What the app answered, by the sequence number of the request. */
    val replies = HashMap<Int, Duml>()
    var questions = 0; private set
    var closed = false; private set

    private val source = units.iterator()
    private val transfers = ArrayDeque<ByteArray>()
    private val fromApp = LogicLinkReader()
    private var named = false
    private var streamStart = 0L
    private var unitsSent = 0L
    private var lastQuestion = 0L

    override fun write(bytes: ByteArray) {
        for (packet in fromApp.accept(bytes)) {
            check(packet.channel == LogicLinkReader.CONTROL) { "channel" }
            val message = checkNotNull(Duml.parse(packet.payload)) { "DUML from the app" }
            if (message.isResponse) { replies[message.sequence] = message; continue }
            check(message.destination == 0x3c && message.set == 0 && message.id == 0x88) { "unexpected request" }
            when (message.payload[0].toInt()) {
                0x17 -> if (ignoredRegistrations > 0) ignoredRegistrations-- else { named = true; answer(message, "18000000") }
                0x1d -> if (named && streamStart == 0L) { streamStart = System.nanoTime(); answer(message, "1d000000") }
                else -> error("unexpected registration")
            }
        }
    }

    override fun read(timeoutMs: Int): ByteArray? {
        if (closed) throw IOException("closed")
        val now = System.nanoTime()
        if (lastQuestion == 0L || now - lastQuestion > 1_000_000_000L) { lastQuestion = now; ask() }
        if (transfers.isEmpty()) nextUnit(timeoutMs)
        return transfers.poll()
    }

    override fun close() { closed = true }

    private fun ask() {
        val identity = ByteArray(64).also { hex("5a56393032").copyInto(it) }
        send(Duml(0xbc, 0x02, questions++, 0x40, 0, 0x81, identity))
        if (streamStart != 0L) send(Duml(0x3c, 0x02, questions++, 0x40, 0, 0x88, hex("1900")))
        // Telemetry, which wants no answer.
        send(Duml(0x92, 0x02, 0x7000, 0x00, 0x23, 0x14, ByteArray(40)))
    }

    private fun nextUnit(timeoutMs: Int) {
        if (streamStart == 0L || !source.hasNext()) { Thread.sleep(minOf(timeoutMs, 5).toLong()); return }
        if (unitsPerSecond != null) {
            val waitMs = (streamStart - System.nanoTime()) / 1_000_000 + unitsSent * 1000 / unitsPerSecond
            if (waitMs > 0) Thread.sleep(minOf(waitMs, timeoutMs.toLong()))
            if (waitMs > timeoutMs) return
        }
        unitsSent++
        source.next().asList().chunked(4096).forEach { transfers.add(LogicLinkReader.packet(LogicLinkReader.VIDEO, it.toByteArray())) }
    }

    private fun answer(request: Duml, payload: String) = send(request.reply(hex(payload)))

    private fun send(message: Duml) { transfers.add(LogicLinkReader.packet(LogicLinkReader.CONTROL, message.toBytes())) }
}
