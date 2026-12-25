package br.eti.serafim.gogglesutils.pcsim

import kotlin.math.hypot

/** What the fingers ask for on the touchpad, in pixels of the device screen. */
sealed interface Gesto {
    data class Mover(val dx: Float, val dy: Float) : Gesto
    data class Rolar(val dx: Float, val dy: Float) : Gesto
    data object FimDaRolagem : Gesto
    data object Toque : Gesto
    data object ToqueLongo : Gesto
    data object Voltar : Gesto
    data object Sair : Gesto
}

/** A point of the goggles' frame. */
data class Lugar(val x: Float, val y: Float)

/** Where a screen of [largura] by [altura] lands in the goggles' frame: whole, centered and undistorted. */
class Encaixe(largura: Int, altura: Int) {
    private val escala = minOf(PcSim.LARGURA.toFloat() / largura, PcSim.ALTURA.toFloat() / altura)
    private val esquerda = (PcSim.LARGURA - largura * escala) / 2
    private val alto = (PcSim.ALTURA - altura * escala) / 2

    val centro get() = Lugar(PcSim.LARGURA / 2f, PcSim.ALTURA / 2f)

    /** The point of the screen that the goggles show at [l]. */
    fun naTela(l: Lugar) = Lugar((l.x - esquerda) / escala, (l.y - alto) / escala)

    /** Where something at [de] gets to by moving ([dx], [dy]) pixels of the screen, without leaving it. */
    fun andar(de: Lugar, dx: Float, dy: Float) = Lugar(
        (de.x + dx * escala).coerceIn(esquerda, PcSim.LARGURA - esquerda - 1),
        (de.y + dy * escala).coerceIn(alto, PcSim.ALTURA - alto - 1),
    )
}

/**
 * Understands the fingers on the black screen: one moves the cursor and, without moving, taps; two scroll and,
 * without moving, go back; three exit, the instant the third one touches, so that exiting depends on nothing else.
 * [ponto] is the size of one dp in pixels of the screen.
 */
class FingerTracker(private val ponto: Float) {
    private var desdeMs = 0L
    private var ultimoMs = 0L
    private var maximo = 0
    private var dedos = 0
    private var x = 0f
    private var y = 0f
    private var desvioX = 0f
    private var desvioY = 0f
    private var andou = false
    private var rolando = false

    /**
     * The fingers on the screen now: how many there are, their midpoint and the time. Zero fingers is the last one
     * leaving.
     */
    fun mudou(quantos: Int, mediaX: Float, mediaY: Float, ms: Long): Gesto? {
        val antes = dedos
        dedos = quantos
        if (quantos == 0) return soltou(ms)
        if (antes == 0) comecou(ms)
        val dx = mediaX - x
        val dy = mediaY - y
        val dt = maxOf(1, ms - ultimoMs)
        x = mediaX
        y = mediaY
        ultimoMs = ms
        if (quantos != antes) {
            // The midpoint jumps when a finger comes or goes, and that is not moving.
            val entrouOTerceiro = quantos >= 3 && maximo < 3
            maximo = maxOf(maximo, quantos)
            return if (entrouOTerceiro) Gesto.Sair else if (quantos < antes) fimDaRolagem() else null
        }
        if (!andou) {
            desvioX += dx
            desvioY += dy
            if (hypot(desvioX, desvioY) < FOLGA_DP * ponto) return null
            andou = true
        }
        return when {
            maximo == 1 -> ganho(hypot(dx, dy) / ponto / dt).let { Gesto.Mover(dx * it, dy * it) }
            maximo == 2 && quantos == 2 -> Gesto.Rolar(dx * GANHO_DA_ROLAGEM, dy * GANHO_DA_ROLAGEM).also { rolando = true }
            else -> null
        }
    }

    /** Android took the fingers for a gesture of its own, such as the one to go home: nobody tapped anything. */
    fun perdeu(): Gesto? {
        dedos = 0
        return fimDaRolagem()
    }

    private fun comecou(ms: Long) {
        desdeMs = ms
        maximo = 0
        desvioX = 0f
        desvioY = 0f
        andou = false
        rolando = false
    }

    private fun soltou(ms: Long): Gesto? {
        val durou = ms - desdeMs
        return when {
            rolando -> fimDaRolagem()
            andou -> null
            maximo == 1 -> if (durou < TOQUE_LONGO_MS) Gesto.Toque else Gesto.ToqueLongo
            maximo == 2 && durou < TOQUE_LONGO_MS -> Gesto.Voltar
            else -> null
        }
    }

    private fun fimDaRolagem(): Gesto? = if (rolando) Gesto.FimDaRolagem.also { rolando = false } else null

    /**
     * Slowly, the cursor moves like the finger, to hit the target; quickly, up to three times as much, to cross the
     * screen.
     */
    private fun ganho(dpPorMs: Float) = 1f + minOf(2f, dpPorMs * 2f)

    companion object {
        const val FOLGA_DP = 8f
        const val TOQUE_LONGO_MS = 500L
        const val GANHO_DA_ROLAGEM = 1.5f
    }
}
