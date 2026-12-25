package br.eti.serafim.gogglesutils.liveview

/** A picture and when it arrived, by System.nanoTime in microseconds. */
class TimedPicture(val picture: AccessUnit, val timeUs: Long)

/**
 * The last second or so of the stream, so that a recording begins with a whole image at the
 * moment it is asked for. As the goggles refresh the image in strips, one that began with
 * the next picture would show, for more than half a second, what the first one left there.
 */
class Preroll(private val opening: StreamOpening) {
    /** @property whole the image is complete from the first picture on. */
    private class Stretch(val first: List<AccessUnit>, val whole: Boolean) {
        val pictures = ArrayList<TimedPicture>()
        var bytes = 0
    }

    private var previous: Stretch? = null
    private var current: Stretch? = null
    private var parameters: Pair<ByteArray?, ByteArray?> = null to null

    /** Takes the next picture, which the opening already observed. */
    fun observe(arrived: TimedPicture) {
        // Other parameters, other stream: what came before does not go in the same file.
        if (parameters.first !== opening.sps || parameters.second !== opening.pps) {
            parameters = opening.sps to opening.pps
            current = null
        }
        val beginning = opening.beginAt(arrived.picture)
        if (beginning != null) {
            previous = current
            current = Stretch(beginning.dropLast(1), arrived.picture.has(AccessUnit.IDR_SLICE))
        }
        val stretch = current ?: return
        stretch.pictures.add(arrived)
        stretch.bytes += arrived.picture.bytes.size
        // A stream that takes this long to begin again: the recording waits for it instead.
        if (stretch.pictures.size > MAX_PICTURES || stretch.bytes > MAX_BYTES) { previous = null; current = null }
    }

    /** The pace of the stream, or that of the goggles on the cable while it is not known. */
    val picturesPerSecond: Int get() {
        val pictures = listOfNotNull(previous, current).maxByOrNull { it.pictures.size }?.pictures ?: return USUAL_PACE
        val timeUs = if (pictures.size < 10) 0 else pictures.last().timeUs - pictures.first().timeUs
        return if (timeUs <= 0) USUAL_PACE else Math.round((pictures.size - 1) * 1e6 / timeUs).toInt().coerceIn(10, 120)
    }

    /**
     * What has to be decoded for the image of the last picture that arrived, which is the
     * last one here, or null when the recording has to wait. The times of those before it
     * only tell their order.
     */
    fun begin(): List<TimedPicture>? {
        val current = current ?: return null
        val from = if (current.whole) current else previous ?: current
        val pictures = from.first + from.pictures.map { it.picture } + (if (from === current) emptyList() else current.pictures.map { it.picture })
        val last = current.pictures.last().timeUs
        return pictures.mapIndexed { i, picture -> TimedPicture(picture, last - (pictures.size - 1 - i) * SQUEEZED_US) }
    }

    private companion object {
        const val MAX_PICTURES = 300
        const val MAX_BYTES = 24 shl 20
        const val SQUEEZED_US = 1000L
        const val USUAL_PACE = 50
    }
}
