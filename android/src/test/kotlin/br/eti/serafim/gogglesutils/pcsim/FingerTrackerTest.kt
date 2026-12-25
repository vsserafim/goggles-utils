package br.eti.serafim.gogglesutils.pcsim

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class FingerTrackerTest {
    private val d = FingerTracker(ponto = 1f)

    @Test
    fun `a still tap clicks, and a long one holds`() {
        assertEquals(null, d.mudou(1, 50f, 50f, 0))
        assertEquals(null, d.mudou(1, 53f, 52f, 40))
        assertEquals(Gesto.Toque, d.mudou(0, 53f, 52f, 90))
        d.mudou(1, 50f, 50f, 1000)
        assertEquals(Gesto.ToqueLongo, d.mudou(0, 50f, 50f, 1600))
    }

    @Test
    fun `a moving finger moves the cursor, faster when in a hurry, and does not click on leaving`() {
        d.mudou(1, 0f, 0f, 0)
        d.mudou(1, 10f, 0f, 100)
        val devagar = d.mudou(1, 11f, 0f, 200) as Gesto.Mover
        val depressa = d.mudou(1, 51f, 0f, 210) as Gesto.Mover
        assertTrue(devagar.dx < 1.1f)
        assertEquals(120f, depressa.dx, 0.1f)
        assertEquals(null, d.mudou(0, 51f, 0f, 220))
    }

    @Test
    fun `two fingers scroll until one leaves, and the one that stays does not move the cursor`() {
        d.mudou(1, 0f, 0f, 0)
        assertEquals(null, d.mudou(2, 100f, 0f, 10))
        assertEquals(Gesto.Rolar(0f, -30f), d.mudou(2, 100f, -20f, 30))
        assertEquals(Gesto.FimDaRolagem, d.mudou(1, 0f, -20f, 40))
        assertEquals(null, d.mudou(1, 0f, -80f, 60))
        assertEquals(null, d.mudou(0, 0f, -80f, 70))
    }

    @Test
    fun `two still fingers go back, and the third exits at once, only once`() {
        d.mudou(1, 0f, 0f, 0)
        d.mudou(2, 100f, 0f, 10)
        assertEquals(null, d.mudou(1, 0f, 0f, 80))
        assertEquals(Gesto.Voltar, d.mudou(0, 0f, 0f, 90))
        d.mudou(1, 0f, 0f, 1000)
        d.mudou(2, 100f, 0f, 1010)
        assertEquals(Gesto.Sair, d.mudou(3, 150f, 0f, 1020))
        assertEquals(null, d.mudou(2, 100f, 0f, 1060))
        assertEquals(null, d.mudou(3, 150f, 0f, 1070))
        assertEquals(null, d.mudou(0, 150f, 0f, 1080))
    }

    @Test
    fun `a finger that Android takes does not click, and the scroll it takes ends`() {
        d.mudou(1, 50f, 50f, 0)
        assertEquals(null, d.perdeu())
        d.mudou(1, 0f, 0f, 1000)
        d.mudou(2, 100f, 0f, 1010)
        d.mudou(2, 100f, -20f, 1030)
        assertEquals(Gesto.FimDaRolagem, d.perdeu())
        d.mudou(1, 50f, 50f, 2000)
        assertEquals(Gesto.Toque, d.mudou(0, 50f, 50f, 2090))
    }

    @Test
    fun `a point of the frame finds its place on the screen`() {
        assertEquals(Lugar(540f, 1200f), Encaixe(1080, 2400).run { naTela(centro) })
        assertEquals(Lugar(0f, 0f), Encaixe(2400, 1080).naTela(Lugar(0f, 108f)))
    }

    @Test
    fun `the cursor moves at the scale of the screen in the frame and does not leave it, in portrait and landscape`() {
        val dePe = Encaixe(1080, 2400)
        assertEquals(Lugar(960f, 630f), dePe.andar(dePe.centro, 0f, 200f))
        assertEquals(Lugar(717f, 0f), dePe.andar(dePe.centro, -5000f, -5000f))
        assertEquals(Lugar(1202f, 1079f), dePe.andar(dePe.centro, 5000f, 5000f))
        val deitada = Encaixe(2400, 1080)
        assertEquals(Lugar(0f, 108f), deitada.andar(deitada.centro, -5000f, -5000f))
    }
}
