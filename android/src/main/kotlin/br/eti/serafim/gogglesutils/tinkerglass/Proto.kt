package br.eti.serafim.gogglesutils.tinkerglass

import java.io.ByteArrayOutputStream

/** Writes protobuf, just enough for the messages used here. */
internal class ProtoWriter {
    private val out = ByteArrayOutputStream()

    private fun varint(value: Long) {
        var v = value
        while (v and 0x7f.inv() != 0L) {
            out.write((v.toInt() and 0x7f) or 0x80)
            v = v ushr 7
        }
        out.write(v.toInt())
    }

    /** Zero is not written: in proto3, a missing field counts as zero. */
    fun number(field: Int, value: Long) = apply {
        if (value != 0L) {
            varint(field.toLong() shl 3)
            varint(value)
        }
    }

    fun bytes(field: Int, value: ByteArray) = apply {
        varint((field.toLong() shl 3) or 2)
        varint(value.size.toLong())
        out.write(value, 0, value.size)
    }

    fun text(field: Int, value: String) = bytes(field, value.toByteArray())
    fun message(field: Int, value: ProtoWriter) = bytes(field, value.toByteArray())
    fun toByteArray(): ByteArray = out.toByteArray()
}

/** Walks through the fields of a message, from [at] to [end]. One that comes cut short ends where the cut is. */
internal class ProtoReader(private val bytes: ByteArray, private var at: Int = 0, private val end: Int = bytes.size) {
    var field = 0
        private set

    /** The value of a numeric field. */
    var number = 0L
        private set

    /** Where the contents of any other field are. */
    private var from = 0
    private var size = 0

    val int: Int get() = number.toInt()
    val text: String get() = String(bytes, from, size)

    /** The fields of the message inside this field. */
    fun inside() = ProtoReader(bytes, from, from + size)

    fun next(): Boolean {
        if (at >= end) return false
        number = 0
        from = at
        size = 0
        val key = varint() ?: return broken()
        field = (key ushr 3).toInt()
        when ((key and 7).toInt()) {
            0 -> number = varint() ?: return broken()
            1 -> return fixed(8)
            5 -> return fixed(4)
            2 -> {
                val n = varint() ?: return broken()
                if (n < 0 || n > end - at) return broken()
                from = at
                size = n.toInt()
                at += size
            }
            else -> return broken()
        }
        return true
    }

    private fun broken(): Boolean {
        at = end
        return false
    }

    private fun varint(): Long? {
        var value = 0L
        for (shift in 0 until 64 step 7) {
            if (at >= end) return null
            val b = bytes[at++].toLong()
            value = value or ((b and 0x7f) shl shift)
            if (b and 0x80 == 0L) return value
        }
        return null
    }

    private fun fixed(n: Int): Boolean {
        if (end - at < n) return broken()
        for (i in 0 until n) number = number or ((bytes[at + i].toLong() and 0xff) shl (8 * i))
        at += n
        return true
    }
}
