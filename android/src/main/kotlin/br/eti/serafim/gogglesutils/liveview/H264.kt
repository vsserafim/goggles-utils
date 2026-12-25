package br.eti.serafim.gogglesutils.liveview

/** One NAL unit of an access unit; offset is where its start code begins. */
class Nal(val type: Int, val offset: Int, val length: Int)

/** Everything of one coded picture, in Annex B format. */
class AccessUnit(val bytes: ByteArray, val nals: List<Nal>) {
    /** The first NAL unit of a type, with its start code, or null. */
    fun nal(type: Int): ByteArray? =
        nals.firstOrNull { it.type == type }?.let { bytes.copyOfRange(it.offset, it.offset + it.length) }

    fun has(type: Int) = nals.any { it.type == type }

    /** The coded image alone, without parameters, delimiters and messages. */
    fun slices(): ByteArray = nals.filter { it.type in SLICES }
        .fold(ByteArray(0)) { all, nal -> all + bytes.copyOfRange(nal.offset, nal.offset + nal.length) }

    /** The frame_num of the picture, which the sequence parameters give the size of; null when malformed. */
    fun frameNumber(parameters: SequenceParameters): Int? {
        val slice = nals.firstOrNull { it.type in SLICES } ?: return null
        var header = slice.offset
        while (bytes[header].toInt() == 0) header++
        return try {
            val bits = BitReader(bytes, header + 2)
            repeat(3) { bits.exp() } // first_mb_in_slice, slice_type, pic_parameter_set_id
            bits.read(parameters.frameNumberBits)
        } catch (_: IndexOutOfBoundsException) { null }
    }

    companion object {
        private val SLICES = 1..5

        /** One whole picture that is not part of a stream, or null when there is none. */
        fun parse(bytes: ByteArray): AccessUnit? =
            AccessUnitSplitter().append(bytes + hex("00000001 0910 00")).firstOrNull()

        const val IDR_SLICE = 5
        const val SEI = 6
        const val SPS = 7
        const val PPS = 8
    }
}

/**
 * Cuts the H.264 stream into pictures, which is what Android's decoder takes, whatever the
 * chunks it comes in. A picture only comes out when what follows it begins. From the goggles
 * that costs no wait: each slice comes with a message and a delimiter right behind it.
 */
class AccessUnitSplitter {
    private class Start(val at: Int, val type: Int)

    private var buffer = ByteArray(1 shl 20)
    private var size = 0
    private var scanned = 0
    private var hasSlice = false
    private val starts = ArrayList<Start>()

    fun append(chunk: ByteArray): List<AccessUnit> {
        if (size + chunk.size > MAX_PICTURE) clear()
        if (size + chunk.size > buffer.size) buffer = buffer.copyOf(maxOf(buffer.size * 2, size + chunk.size))
        chunk.copyInto(buffer, size)
        size += chunk.size
        val pictures = ArrayList<AccessUnit>(1)
        // The start code, the NAL header and the byte after it, which tells a new picture.
        while (scanned + 4 < size) {
            if (!isStartCode(buffer, scanned)) { scanned++; continue }
            val at = if (scanned > 0 && buffer[scanned - 1] == ZERO) scanned - 1 else scanned
            val type = buffer.u8(scanned + 3) and 0x1f
            when {
                starts.isEmpty() -> {
                    // The rest of a picture whose beginning did not come.
                    if (!beginsPicture(type, buffer.u8(scanned + 4))) { scanned += 4; continue }
                    discard(at)
                }
                hasSlice && beginsPicture(type, buffer.u8(scanned + 4)) -> {
                    pictures.add(picture(at))
                    discard(at)
                }
            }
            starts.add(Start(if (starts.isEmpty()) 0 else at, type))
            if (type in 1..5) hasSlice = true
            scanned += 4
        }
        return pictures
    }

    private fun picture(end: Int) = AccessUnit(
        buffer.copyOf(end),
        starts.mapIndexed { i, start ->
            Nal(start.type, start.at, (if (i + 1 < starts.size) starts[i + 1].at else end) - start.at)
        },
    )

    /** Drops the bytes before a position, with the NAL units they hold. */
    private fun discard(count: Int) {
        buffer.copyInto(buffer, 0, count, size)
        size -= count
        scanned -= count
        starts.clear()
        hasSlice = false
    }

    private fun clear() {
        size = 0
        scanned = 0
        starts.clear()
        hasSlice = false
    }

    companion object {
        private const val ZERO: Byte = 0
        private const val MAX_PICTURE = 8 shl 20

        /** True when a chunk of the stream starts exactly where a picture does. */
        fun beginsPicture(chunk: ByteArray): Boolean {
            val code = if (chunk.size > 5 && chunk[0] == ZERO && isStartCode(chunk, 1)) 1 else 0
            return chunk.size > code + 4 && isStartCode(chunk, code) &&
                beginsPicture(chunk.u8(code + 3) and 0x1f, chunk.u8(code + 4))
        }

        // Rec. H.264, 7.4.1.2.3: after a slice, these NAL types begin another picture, and
        // so does a slice whose first_mb_in_slice, the Exp-Golomb code right after the
        // header, is 0: a single 1 bit.
        private fun beginsPicture(type: Int, next: Int) =
            type in 6..9 || type in 14..18 || (type == 1 || type == 5) && next and 0x80 != 0

        private fun isStartCode(bytes: ByteArray, at: Int) =
            bytes[at] == ZERO && bytes[at + 1] == ZERO && bytes[at + 2].toInt() == 1
    }
}

/** What the decoder and the diagnostics need from a sequence parameter set. */
class SequenceParameters(
    val profile: Int, val level: Int, val width: Int, val height: Int, val referenceFrames: Int, val frameNumberBits: Int,
) {
    override fun toString() = "${width}x$height, profile $profile, level ${level / 10}.${level % 10}, $referenceFrames reference frame(s)"

    companion object {
        private val HIGH_PROFILES = setOf(100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135)

        /** Reads an SPS NAL unit with its start code; null when it is malformed
         *  or carries scaling matrices, which the goggles are not known to send. */
        fun parse(nal: ByteArray): SequenceParameters? = try { read(nal) } catch (_: IndexOutOfBoundsException) { null }

        private fun read(nal: ByteArray): SequenceParameters? {
            val header = nal.indexOfFirst { it.toInt() != 0 } + 1
            val profile = nal.u8(header + 1)
            val level = nal.u8(header + 3)
            val bits = BitReader(nal, header + 4)
            bits.exp() // seq_parameter_set_id
            var chroma = 1
            if (profile in HIGH_PROFILES) {
                chroma = bits.exp()
                if (chroma == 3) bits.bit()
                bits.exp(); bits.exp(); bits.bit() // bit depths, transform bypass
                if (bits.bit() == 1) return null // scaling matrices: not expected, not read
            }
            val frameNumberBits = bits.exp() + 4 // log2_max_frame_num
            if (frameNumberBits > 16) return null
            when (bits.exp()) { // pic_order_cnt_type
                0 -> bits.exp()
                1 -> { bits.bit(); bits.exp(); bits.exp(); repeat(bits.exp().coerceAtMost(255)) { bits.exp() } }
            }
            val references = bits.exp()
            bits.bit()
            val widthMbs = bits.exp() + 1
            val heightUnits = bits.exp() + 1
            val frameOnly = bits.bit()
            if (frameOnly == 0) bits.bit()
            bits.bit()
            var width = widthMbs * 16
            var height = heightUnits * 16 * (2 - frameOnly)
            if (bits.bit() == 1) {
                val unitX = if (chroma == 1 || chroma == 2) 2 else 1
                val unitY = (if (chroma == 1) 2 else 1) * (2 - frameOnly)
                width -= unitX * (bits.exp() + bits.exp())
                height -= unitY * (bits.exp() + bits.exp())
            }
            if (width !in 16..8192 || height !in 16..8192) return null
            return SequenceParameters(profile, level, width, height, references, frameNumberBits)
        }
    }
}

/** Reads the payload of a NAL unit, skipping its emulation prevention bytes. */
private class BitReader(private val bytes: ByteArray, private var at: Int) {
    private var left = 8
    private var zeros = 0

    fun bit(): Int {
        if (left == 0) {
            zeros = if (bytes[at].toInt() == 0) zeros + 1 else 0
            at++
            if (zeros >= 2 && bytes[at].toInt() == 3) { at++; zeros = 0 }
            left = 8
        }
        left--
        return bytes[at].toInt() shr left and 1
    }

    fun read(count: Int): Int {
        var value = 0
        repeat(count) { value = value shl 1 or bit() }
        return value
    }

    /** An Exp-Golomb code, ue(v); the signed ones are only skipped, so they read the same. */
    fun exp(): Int {
        var length = 0
        while (bit() == 0) if (++length > 31) throw IndexOutOfBoundsException()
        var value = 1
        repeat(length) { value = value shl 1 or bit() }
        return value - 1
    }
}
