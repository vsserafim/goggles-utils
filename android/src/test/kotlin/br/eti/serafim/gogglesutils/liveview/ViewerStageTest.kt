package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.liveview.ViewerStage.CONNECTING
import br.eti.serafim.gogglesutils.liveview.ViewerStage.FROZEN
import br.eti.serafim.gogglesutils.liveview.ViewerStage.NO_ANSWER
import br.eti.serafim.gogglesutils.liveview.ViewerStage.NO_IMAGE
import br.eti.serafim.gogglesutils.liveview.ViewerStage.NO_VIDEO
import br.eti.serafim.gogglesutils.liveview.ViewerStage.SHOWING
import org.junit.Assert.assertEquals
import org.junit.Test

class ViewerStageTest {
    /** Everything in seconds; the session began at 0. */
    private fun at(now: Double, answered: Double? = null, firstVideo: Double? = null, lastVideo: Double? = null, lastImage: Double? = null): ViewerStage {
        fun ns(seconds: Double) = (seconds * 1e9).toLong()
        return ViewerStage.of(ns(now), 0, answered?.let(::ns), firstVideo?.let(::ns), lastVideo?.let(::ns), lastImage?.let(::ns))
    }

    @Test fun beforeTheFirstImage() {
        assertEquals(CONNECTING, at(1.0))
        assertEquals(NO_ANSWER, at(5.1))
        assertEquals(CONNECTING, at(4.0, answered = 0.5))
        assertEquals(NO_VIDEO, at(5.1, answered = 0.5))
        assertEquals("the video just came", CONNECTING, at(60.0, answered = 0.5, firstVideo = 59.8, lastVideo = 60.0))
        assertEquals(NO_IMAGE, at(60.0, answered = 0.5, firstVideo = 54.0, lastVideo = 60.0))
    }

    @Test fun afterTheFirstImage() {
        assertEquals(SHOWING, at(60.0, 0.5, 1.0, 60.0, 59.95))
        assertEquals("nothing is called live without a new image", FROZEN, at(60.0, 0.5, 1.0, 58.0, 58.0))
        assertEquals(NO_VIDEO, at(60.0, 0.5, 1.0, 54.0, 54.0))
        assertEquals(NO_IMAGE, at(60.0, 0.5, 1.0, 60.0, 54.0))
    }
}
