package br.eti.serafim.gogglesutils.tinkerglass

/** What arrives in pieces of any size, until there is enough of it to take. */
private class Pending {
    var bytes = ByteArray(64 * 1024)
        private set
    var from = 0
        private set
    private var to = 0

    val size: Int get() = to - from

    fun u8(i: Int) = bytes[from + i].toInt() and 0xff

    fun add(b: ByteArray, at: Int, n: Int) {
        if (to + n > bytes.size) {
            val room = if (size + n > bytes.size) ByteArray(maxOf(2 * bytes.size, size + n)) else bytes
            bytes.copyInto(room, 0, from, to)
            bytes = room
            to = size
            from = 0
        }
        b.copyInto(bytes, to, at, at + n)
        to += n
    }

    fun drop(n: Int) {
        from += n
        if (from == to) clear()
    }

    fun clear() {
        from = 0
        to = 0
    }
}

/**
 * The frames of the link: `T`, the version, the channel, a byte that is always zero, the size in four bytes from the
 * lowest to the highest, and that many bytes.
 */
internal class FrameSplitter {
    class Frame(val channel: Int, val bytes: ByteArray)

    private val pending = Pending()

    fun add(b: ByteArray, n: Int) = pending.add(b, 0, n)

    /** The next whole frame, or null until more bytes come. */
    fun next(): Frame? {
        while (true) {
            // The rest of a frame from whoever used the link before: the next frame starts in another transfer.
            if (pending.size > 0 && pending.u8(0) != MARK || pending.size > 1 && pending.u8(1) != VERSION) pending.clear()
            if (pending.size < HEADER) return null
            val n = pending.u8(4) or (pending.u8(5) shl 8) or (pending.u8(6) shl 16) or (pending.u8(7) shl 24)
            if (n !in 0..MAX_PAYLOAD) {
                pending.clear()
                return null
            }
            if (pending.size < HEADER + n) return null
            val known = pending.u8(3) == 0
            val at = pending.from + HEADER
            val frame = Frame(pending.u8(2), pending.bytes.copyOfRange(at, at + n))
            pending.drop(HEADER + n)
            if (known) return frame
        }
    }

    companion object {
        const val HEADER = 8
        const val MAX_PAYLOAD = 64 * 1024
        private const val MARK = 'T'.code
        private const val VERSION = 1

        /** Puts in [frame], which already has its [n] bytes after the header, the header itself. */
        fun writeHeader(frame: ByteArray, channel: Int, n: Int) {
            frame[0] = MARK.toByte()
            frame[1] = VERSION.toByte()
            frame[2] = channel.toByte()
            frame[3] = 0
            for (i in 0..3) frame[4 + i] = (n ushr (8 * i)).toByte()
        }
    }
}

/**
 * The records of PC Display and of Screen Cast, inside a channel: the size in four bytes, from the highest to the
 * lowest, and that many bytes, up to [max].
 */
internal class RecordSplitter(private val max: Int) {
    private val pending = Pending()

    /**
     * Calls [onRecord], with the bytes, where the record starts and where it ends, for each one that [b] completes.
     * Returns false if what came is not from this protocol.
     */
    fun add(b: ByteArray, onRecord: (ByteArray, Int, Int) -> Unit): Boolean {
        pending.add(b, 0, b.size)
        while (pending.size >= 4) {
            val n = (pending.u8(0) shl 24) or (pending.u8(1) shl 16) or (pending.u8(2) shl 8) or pending.u8(3)
            if (n !in 1..max) return false
            if (pending.size < 4 + n) break
            val at = pending.from + 4
            onRecord(pending.bytes, at, at + n)
            pending.drop(4 + n)
        }
        return true
    }

    companion object {
        /** [parts], one after the other, as a single record. */
        fun record(vararg parts: ByteArray): ByteArray {
            val n = parts.sumOf { it.size }
            val r = ByteArray(4 + n)
            for (i in 0..3) r[i] = (n ushr (24 - 8 * i)).toByte()
            var at = 4
            for (p in parts) {
                p.copyInto(r, at)
                at += p.size
            }
            return r
        }
    }
}
