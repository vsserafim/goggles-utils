package br.eti.serafim.gogglesutils.liveview

/**
 * Where a decoder can begin in the stream of the goggles.
 *
 * They send one IDR picture, when they start encoding, and from there on only pictures that
 * refresh the image in strips, so whoever arrives later has nothing to begin with, and some
 * decoders show nothing without an IDR. So that first picture is kept and put in front of
 * the next one that has the number right after it. Each picture refers only to the one
 * before, so the result is a regular stream, and its image is exact once all the strips
 * passed: 29 pictures in a capture of the real goggles.
 */
class StreamOpening(kept: AccessUnit? = null) {
    /** The last IDR picture, with the parameters ahead of it. */
    @Volatile var kept: AccessUnit? = null
        private set
    var sps: ByteArray? = null
        private set
    var pps: ByteArray? = null
        private set
    private var parameters: SequenceParameters? = null

    init { kept?.let(::observe) }

    /** Takes note of a picture. All of them go through here, in order. */
    fun observe(picture: AccessUnit) {
        picture.nal(AccessUnit.SPS)?.let { if (!it.contentEquals(sps)) { sps = it; parameters = SequenceParameters.parse(it); kept = null } }
        picture.nal(AccessUnit.PPS)?.let { if (!it.contentEquals(pps)) { pps = it; kept = null } }
        if (picture.has(AccessUnit.IDR_SLICE)) kept = AccessUnit.parse((sps ?: return) + (pps ?: return) + picture.slices())
    }

    /** The pictures to begin with when the stream can begin at this one, already observed, or null. */
    fun beginAt(picture: AccessUnit): List<AccessUnit>? {
        val kept = kept
        return when {
            sps == null || pps == null -> null
            picture.has(AccessUnit.IDR_SLICE) -> kept?.let(::listOf)
            kept != null && parameters?.let { it.referenceFrames == 1 && it.frameNumberBits <= MAX_NUMBER_BITS } == true ->
                if (picture.frameNumber(parameters!!) == 1) listOf(kept, picture) else null
            // Without an IDR this is the best there is, and not every decoder takes it.
            picture.has(AccessUnit.SPS) -> listOf(picture)
            else -> null
        }
    }

    private companion object {
        // With more, the number after the IDR's would take too long to come again.
        const val MAX_NUMBER_BITS = 8
    }
}
