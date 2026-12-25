package br.eti.serafim.gogglesutils.liveview

import kotlin.random.Random

/**
 * The goggles LiveView session over UDP: a port of LiveProtocol.cs, from the MIT versions of
 * knpuma/goggle-3-liveview, and of its tests. The receiver is single-threaded.
 */
class LiveProtocol(private val session: Int = Random.nextInt(0x10000)) {
    class Result(val video: ByteArray?, val acknowledgement: ByteArray?, val handshakeConfirmed: Boolean)

    private class Unit(count: Int) {
        val parts = arrayOfNulls<ByteArray>(count)
        var received = 0
        var complete = false
    }

    // Completed units keep a marker against duplicates, but not their payload.
    private val units = LinkedHashMap<Int, Unit>()

    /** Units given up with parts missing, which is video lost between the goggles and here. */
    var incompleteUnits = 0
        private set

    fun createHandshake(): ByteArray {
        val bytes = HANDSHAKE.copyOf()
        bytes.putLe16(2, session)
        bytes[7] = headerXor(bytes)
        return bytes
    }

    fun accept(message: ByteArray): Result {
        if (message.size < 8 || message.le16(0) and 0x7fff != message.size ||
            message.le16(2) != session || message[7] != headerXor(message)
        ) return NOTHING
        if (message[6].toInt() == 0) return Result(null, null, true)
        if (message[6].toInt() != 2 || message.size < VIDEO_HEADER) return NOTHING
        val count = message.u8(17) and 0x7f
        val part = (message.u8(17) shr 7) or (message.u8(18) shl 1) or (message.u8(19) shl 9)
        if (count == 0 || part >= count) return NOTHING
        val sequence = message.le16(4)
        val key = ((sequence and 0xfff8) - part * 8) and 0xffff
        val unit = units[key] ?: Unit(count).also {
            if (units.size >= MAX_UNITS && !units.remove(units.keys.first())!!.complete) incompleteUnits++
            units[key] = it
        }
        if (unit.parts.size != count) return NOTHING
        val acknowledgement = if (part + 1 == count) createAck(sequence) else null
        if (unit.complete || unit.parts[part] != null) return Result(null, acknowledgement, false)
        unit.parts[part] = message.copyOfRange(VIDEO_HEADER, message.size)
        unit.received++
        if (unit.received != count) return Result(null, acknowledgement, false)
        val video = ByteArray(unit.parts.sumOf { it!!.size })
        var offset = 0
        for (i in 0 until count) {
            val bytes = unit.parts[i]!!
            bytes.copyInto(video, offset)
            offset += bytes.size
            unit.parts[i] = null
        }
        unit.complete = true
        return Result(video, acknowledgement, false)
    }

    private fun createAck(sequence: Int): ByteArray {
        val bytes = ACK.copyOf()
        bytes.putLe16(2, session)
        bytes.putLe16(8, sequence)
        bytes.putLe16(10, sequence)
        bytes[7] = headerXor(bytes)
        return bytes
    }

    companion object {
        private const val VIDEO_HEADER = 20
        private const val MAX_UNITS = 32
        private val NOTHING = Result(null, null, false)
        private val HANDSHAKE = hex(
            "3080000000000000d0e964006400c005" +
                "1400000a0064006400c0051400006400" +
                "14006400c00514000064000101040a02",
        )
        private val ACK = hex("1e80000000000400000000000000d0e9d0e90000d0e9d8e9000000000000")

        fun headerXor(bytes: ByteArray): Byte {
            var result = 0
            for (i in 0 until 7) result = result xor bytes[i].toInt()
            return result.toByte()
        }
    }
}
