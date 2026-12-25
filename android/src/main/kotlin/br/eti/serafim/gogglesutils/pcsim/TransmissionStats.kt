package br.eti.serafim.gogglesutils.pcsim

/**
 * The tally for the criterion of the test: 60 frames/s for 10 minutes without dropping. Each stretch goes from a
 * connection to its drop, and is measured second by second.
 */
class TransmissionStats(private val fps: Int, private val inicioNs: Long) {
    data class Segundo(val quadros: Int, val mbps: Double, val maiorIntervaloMs: Double, val maiorQuadro: Int)

    var quadros = 0L
        private set
    var piorSegundo = Int.MAX_VALUE
        private set
    private var ultimoNs = inicioNs
    private var segundoNs = inicioNs
    private var noSegundo = 0
    private var bytes = 0L
    private var maiorIntervaloNs = 0L
    private var maiorQuadro = 0
    private var bonsDesdeNs = inicioNs
    private var quadrosBons = 0L

    val duracaoS: Double get() = (ultimoNs - inicioNs) / 1e9
    val media: Double get() = if (ultimoNs > inicioNs) quadros / duracaoS else 0.0

    /** For how long, without dropping, no second has been below 95% of the frames asked for. */
    val bonsSeguidosS: Double get() = (segundoNs - bonsDesdeNs) / 1e9

    /**
     * Whether there have been 10 minutes in a row of good seconds, with their average less than 1% away from the one
     * asked for.
     */
    var cumpriu = false
        private set

    fun bom(s: Segundo) = s.quadros >= fps * 0.95

    /**
     * Counts a frame that went out at [agoraNs], and returns the measurement of the second that it closes, if it
     * closes one.
     */
    fun saiu(tamanho: Int, agoraNs: Long): Segundo? {
        quadros++
        noSegundo++
        bytes += tamanho
        maiorQuadro = maxOf(maiorQuadro, tamanho)
        maiorIntervaloNs = maxOf(maiorIntervaloNs, agoraNs - ultimoNs)
        ultimoNs = agoraNs
        val passou = agoraNs - segundoNs
        if (passou < 1_000_000_000L) return null
        // By the real duration: the second closes at the first frame after it, which may be late.
        val taxa = Math.round(noSegundo * 1e9 / passou).toInt()
        val s = Segundo(taxa, bytes * 8e3 / passou, maiorIntervaloNs / 1e6, maiorQuadro)
        piorSegundo = minOf(piorSegundo, taxa)
        segundoNs = agoraNs
        if (bom(s)) {
            quadrosBons += noSegundo
            if (bonsSeguidosS >= CRITERIO_S && quadrosBons / bonsSeguidosS >= fps * 0.99) cumpriu = true
        } else {
            bonsDesdeNs = agoraNs
            quadrosBons = 0
        }
        noSegundo = 0
        bytes = 0
        maiorIntervaloNs = 0
        maiorQuadro = 0
        return s
    }

    companion object {
        const val CRITERIO_S = 600
    }
}
