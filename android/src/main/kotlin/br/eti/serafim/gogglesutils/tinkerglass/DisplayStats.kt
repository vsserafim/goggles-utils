package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.util.Locale

/** What the goggles did with the video that they received. One thread counts and another one asks. */
internal class DisplayStats {
    /** The latest round trips, each one with the difference between the two clocks that it gave, in microseconds. */
    private val roundTrips = ArrayDeque<Pair<Double, Double>>()
    private val decodeMs = ArrayList<Double>()
    private val toScreenMs = ArrayList<Double>()
    private var sinceUs = 0L
    private var lostBefore = 0

    @get:Synchronized
    var shown = 0L
        private set

    @get:Synchronized
    var lost = 0
        private set

    @Synchronized
    fun pong(p: FromPcDisplay.Pong, nowUs: Long) {
        val roundTrip = (nowUs - p.sentUs).toDouble()
        roundTrips.addLast(roundTrip to p.gogglesUs - (p.sentUs + roundTrip / 2))
        if (roundTrips.size > 8) roundTrips.removeFirst()
    }

    @Synchronized
    fun shown(f: FromPcDisplay.Shown) {
        shown++
        lost = f.lost
        decodeMs += f.decodeUs / 1e3
        // The clocks drift apart during a transmission: the fastest of the latest round trips tells the most.
        roundTrips.minByOrNull { it.first }?.let { (_, difference) -> toScreenMs += (f.gogglesUs - difference - f.sentUs) / 1e3 }
    }

    /** What happened since the last call. */
    @Synchronized
    fun take(nowUs: Long): UiText {
        val seconds = (nowUs - sinceUs) / 1e6
        val text = if (decodeMs.isEmpty() || toScreenMs.isEmpty() || seconds <= 0) {
            UiText(R.string.goggles_nothing, ingles = "no frame on the screen of the goggles")
        } else {
            val values = arrayOf<Any>(decodeMs.size / seconds, middle(decodeMs), middle(toScreenMs), toScreenMs.max())
            UiText(
                R.string.goggles_second, *values,
                ingles = "on the goggles, %.1f fps, decoded in %.1f ms, from sending to screen %.1f ms, worst %.1f ms"
                    .format(Locale.ROOT, *values),
            )
        }
        val missing = lost - lostBefore
        sinceUs = nowUs
        lostBefore = lost
        decodeMs.clear()
        toScreenMs.clear()
        if (missing <= 0) return text
        val losses = UiText(R.plurals.goggles_lost, missing, quantos = missing, ingles = "$missing lost")
        return UiText(R.string.stats_more, text, losses, ingles = "${text.ingles}, ${losses.ingles}")
    }

    private fun middle(values: List<Double>) = values.sorted()[values.size / 2]
}
