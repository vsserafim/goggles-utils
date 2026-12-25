package br.eti.serafim.gogglesutils.liveview

/**
 * One message of DUML, the control protocol between the modules of DJI equipment. An
 * address is a module type in the low 5 bits and an index in the other 3.
 */
class Duml(
    val source: Int,
    val destination: Int,
    val sequence: Int,
    val flags: Int,
    val set: Int,
    val id: Int,
    val payload: ByteArray,
) {
    val isResponse: Boolean get() = flags and RESPONSE != 0

    /** True for a request that is sent again until it has an answer. */
    val wantsReply: Boolean get() = !isResponse && flags and REPLY_POLICY != 0

    fun reply(payload: ByteArray) = Duml(destination, source, sequence, RESPONSE, set, id, payload)

    fun toBytes(): ByteArray {
        val bytes = ByteArray(OVERHEAD + payload.size)
        check(bytes.size <= MAX_LENGTH) { "DUML message too long" }
        bytes[0] = MAGIC
        bytes.putLe16(1, bytes.size or VERSION)
        bytes[3] = crc8(bytes, 3).toByte()
        bytes[4] = source.toByte()
        bytes[5] = destination.toByte()
        bytes.putLe16(6, sequence)
        bytes[8] = flags.toByte()
        bytes[9] = set.toByte()
        bytes[10] = id.toByte()
        payload.copyInto(bytes, 11)
        bytes.putLe16(bytes.size - 2, crc16(bytes, bytes.size - 2))
        return bytes
    }

    companion object {
        const val REQUEST = 0x40
        private const val RESPONSE = 0x80
        private const val REPLY_POLICY = 0x60
        private const val MAGIC: Byte = 0x55
        private const val VERSION = 1 shl 10
        private const val MAX_LENGTH = 0x3ff
        private const val OVERHEAD = 13

        /** The message that fills these bytes, or null when they are not exactly one. */
        fun parse(bytes: ByteArray): Duml? {
            if (bytes.size < OVERHEAD || bytes[0] != MAGIC || bytes.le16(1) != bytes.size or VERSION) return null
            if (bytes.u8(3) != crc8(bytes, 3) || bytes.le16(bytes.size - 2) != crc16(bytes, bytes.size - 2)) return null
            return Duml(bytes.u8(4), bytes.u8(5), bytes.le16(6), bytes.u8(8), bytes.u8(9), bytes.u8(10),
                bytes.copyOfRange(11, bytes.size - 2))
        }

        private fun crc8(bytes: ByteArray, length: Int) = crc(bytes, length, seed = 0x77, polynomial = 0x8c)

        private fun crc16(bytes: ByteArray, length: Int) = crc(bytes, length, seed = 0x3692, polynomial = 0x8408)

        // Both are reflected, with seeds of DJI's own.
        private fun crc(bytes: ByteArray, length: Int, seed: Int, polynomial: Int): Int {
            var crc = seed
            for (i in 0 until length) {
                crc = crc xor bytes.u8(i)
                repeat(8) { crc = if (crc and 1 != 0) (crc ushr 1) xor polynomial else crc ushr 1 }
            }
            return crc
        }
    }
}
