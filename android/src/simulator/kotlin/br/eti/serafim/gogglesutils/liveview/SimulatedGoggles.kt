package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.cable.CablePipe
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import java.util.ArrayDeque

/**
 * The goggles side of the cable, as far as the viewers of this repository know it:
 * RNDIS, ARP and the LiveView port. It shows that the app agrees with those viewers,
 * not how the real goggles behave on an Android phone.
 *
 * @param units H.264 units to send, in order; the stream goes silent when they end.
 * @param unitsPerSecond pace of the stream, or null to send as fast as it is read.
 * @param packetsPerTransfer RNDIS packets put together in each USB transfer.
 * @param silentSessions how many sessions get an answer and no video, as without LiveView sharing.
 */
class SimulatedGoggles(
    units: Sequence<ByteArray>,
    private val unitsPerSecond: Int? = null,
    private val packetsPerTransfer: Int = 1,
    private val silentSessions: Int = 0,
) : CablePipe {
    var acknowledgements = 0; private set
    var sessions = 0; private set
    var arpReplies = 0; private set
    var halted = false; private set
    var closed = false; private set

    private val source = units.iterator()
    private val responses = ArrayDeque<ByteArray>()
    private val packets = ArrayDeque<ByteArray>()
    private var session = -1
    private var sequence = 0xff00
    private var streamStart = 0L
    private var unitsSent = 0L

    override fun mandarControle(mensagem: ByteArray) {
        check(mensagem.le32(4) == mensagem.size) { "RNDIS message length" }
        val id = mensagem.le32(8)
        when (mensagem.le32(0)) {
            2 -> responses.add(answer(2, id, 52).apply { putLe32(16, 1); putLe32(32, 1); putLe32(36, 0x4000) })
            3 -> halted = true
            4 -> {
                // A status indication ahead of the answer, which the app has to skip.
                responses.add(ByteArray(20).apply { putLe32(0, 7); putLe32(4, 20) })
                responses.add(answer(4, id, 30).apply { putLe32(16, 6); putLe32(20, 16); HOST_MAC.copyInto(this, 24) })
            }
            5 -> responses.add(answer(5, id, 16))
            else -> error("unexpected RNDIS command")
        }
    }

    override fun lerControle(destino: ByteArray): Int {
        val response = responses.poll() ?: return 0
        response.copyInto(destino)
        return response.size
    }

    override fun escrever(b: ByteArray, n: Int) {
        check(b.le32(0) == 1 && b.le32(4) == n) { "RNDIS packet" }
        check(b.size > n) { "the byte to spare" }
        val frame = b.copyOfRange(8 + b.le32(8), 8 + b.le32(8) + b.le32(12))
        check(frame.copyOfRange(6, 12).contentEquals(HOST_MAC)) { "source address" }
        when (frame.be16(12)) {
            0x0806 -> if (frame.be16(20) == 1) packets.add(arp(2)) else arpReplies++
            0x0800 -> {
                check(GogglesUdp.checksum(frame, 14, 20) == 0) { "IPv4 checksum" }
                check(frame.be16(34) == 12346 && frame.be16(36) == 9003) { "UDP ports" }
                liveView(frame.copyOfRange(42, 34 + frame.be16(38)))
            }
            else -> error("unexpected frame")
        }
    }

    override fun ler(destino: ByteArray, prazoMs: Int): Int {
        if (closed) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "closed"))
        if (packets.isEmpty()) nextUnit(prazoMs)
        var length = 0
        repeat(packetsPerTransfer) {
            val frame = packets.poll() ?: return@repeat
            destino.putLe32(length, 1)
            destino.putLe32(length + 4, 44 + frame.size)
            destino.putLe32(length + 8, 36)
            destino.putLe32(length + 12, frame.size)
            frame.copyInto(destino, length + 44)
            length += 44 + frame.size
        }
        return length
    }

    override fun close() { closed = true }

    /** Has the goggles ask for the Ethernet address of the host, as they may at any time. */
    fun askForHost() { packets.add(arp(1)) }

    private fun liveView(message: ByteArray) {
        check(message[7] == LiveProtocol.headerXor(message)) { "header check" }
        when (message.size) {
            48 -> {
                if (session < 0) streamStart = System.nanoTime()
                if (message.le16(2) != session) sessions++
                session = message.le16(2)
                packets.add(datagram(message(ByteArray(0), type = 0, sequence = 0)))
            }
            30 -> { check(message.le16(2) == session); acknowledgements++ }
            else -> error("unexpected LiveView message")
        }
    }

    private fun nextUnit(timeoutMs: Int) {
        if (session < 0 || sessions <= silentSessions || !source.hasNext()) { Thread.sleep(minOf(timeoutMs, 5).toLong()); return }
        if (unitsPerSecond != null) {
            val waitMs = (streamStart - System.nanoTime()) / 1_000_000 + unitsSent * 1000 / unitsPerSecond
            if (waitMs > 0) Thread.sleep(minOf(waitMs, timeoutMs.toLong()))
            if (waitMs > timeoutMs) return
        }
        unitsSent++
        val parts = source.next().asList().chunked(PART).map { it.toByteArray() }
        check(parts.size <= 127) { "unit too large for the protocol" }
        parts.forEachIndexed { part, payload ->
            val header = ByteArray(12)
            header[9] = (parts.size or ((part and 1) shl 7)).toByte()
            header[10] = (part shr 1).toByte()
            header[11] = (part shr 9).toByte()
            packets.add(datagram(message(header + payload, type = 2, sequence = sequence)))
            sequence = (sequence + 8) and 0xffff
        }
    }

    private fun message(body: ByteArray, type: Int, sequence: Int): ByteArray {
        val bytes = ByteArray(8 + body.size)
        bytes.putLe16(0, bytes.size or 0x8000)
        bytes.putLe16(2, session)
        bytes.putLe16(4, sequence)
        bytes[6] = type.toByte()
        bytes[7] = LiveProtocol.headerXor(bytes)
        body.copyInto(bytes, 8)
        return bytes
    }

    private fun datagram(payload: ByteArray): ByteArray {
        val frame = ByteArray(42 + payload.size)
        HOST_MAC.copyInto(frame, 0)
        GOGGLES_MAC.copyInto(frame, 6)
        frame.putBe16(12, 0x0800)
        frame[14] = 0x45
        frame.putBe16(16, 28 + payload.size)
        // The "don't fragment" flag, which the app must not take for a fragment.
        frame.putBe16(20, 0x4000)
        frame[22] = 64
        frame[23] = 17
        hex("c0a83c02c0a83c01").copyInto(frame, 26)
        frame.putBe16(34, 9003)
        frame.putBe16(36, 12346)
        frame.putBe16(38, 8 + payload.size)
        payload.copyInto(frame, 42)
        return frame
    }

    private fun arp(operation: Int): ByteArray {
        val frame = ByteArray(42)
        HOST_MAC.copyInto(frame, 0)
        GOGGLES_MAC.copyInto(frame, 6)
        hex("0806000108000604").copyInto(frame, 12)
        frame.putBe16(20, operation)
        GOGGLES_MAC.copyInto(frame, 22)
        hex("c0a83c02").copyInto(frame, 28)
        HOST_MAC.copyInto(frame, 32)
        hex("c0a83c01").copyInto(frame, 38)
        return frame
    }

    private fun answer(type: Int, id: Int, size: Int) = ByteArray(size).apply {
        putLe32(0, type or 0x80000000.toInt())
        putLe32(4, size)
        putLe32(8, id)
    }

    private companion object {
        const val PART = 1400
        val HOST_MAC = hex("024733000001")
        val GOGGLES_MAC = hex("024733000002")
    }
}
