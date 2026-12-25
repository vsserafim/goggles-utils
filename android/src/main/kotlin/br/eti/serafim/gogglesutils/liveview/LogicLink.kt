package br.eti.serafim.gogglesutils.liveview

/**
 * The tunnel between the goggles and a phone that is their accessory: packets of a few
 * channels in one stream of bytes. So far each packet came in a USB transfer of its own,
 * but nothing here depends on it.
 */
class LogicLinkReader {
    class Packet(val channel: Int, val payload: ByteArray)

    private var rest = ByteArray(0)

    /** Bytes that belonged to no packet, which means something was lost on the way. */
    var skippedBytes = 0L
        private set

    fun accept(transfer: ByteArray): List<Packet> {
        val bytes = if (rest.isEmpty()) transfer else rest + transfer
        val packets = ArrayList<Packet>(1)
        var at = 0
        while (bytes.size - at >= HEADER) {
            val length = bytes.le32(at + 4)
            if (bytes.le16(at) != MAGIC || length !in 0..MAX_PAYLOAD) { at++; skippedBytes++; continue }
            if (bytes.size - at - HEADER < length) break
            packets.add(Packet(bytes.le16(at + 2), bytes.copyOfRange(at + HEADER, at + HEADER + length)))
            at += HEADER + length
        }
        rest = bytes.copyOfRange(at, bytes.size)
        return packets
    }

    companion object {
        const val CONTROL = 0x5749
        const val VIDEO = 0x574a
        private const val MAGIC = 0xcc55
        private const val HEADER = 8
        private const val MAX_PAYLOAD = 1 shl 16

        fun packet(channel: Int, payload: ByteArray): ByteArray {
            val bytes = ByteArray(HEADER + payload.size)
            bytes.putLe16(0, MAGIC)
            bytes.putLe16(2, channel)
            bytes.putLe32(4, payload.size)
            payload.copyInto(bytes, HEADER)
            return bytes
        }
    }
}
