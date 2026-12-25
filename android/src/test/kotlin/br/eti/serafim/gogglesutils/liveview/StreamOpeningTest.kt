package br.eti.serafim.gogglesutils.liveview

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/**
 * slices.h264 refreshes the image as the goggles do: one IDR at the start, one reference,
 * and picture numbers of 5 bits, so that the 34th picture is number 1 again.
 */
class StreamOpeningTest {
    private val pictures = AccessUnitSplitter().append(javaClass.getResourceAsStream("/slices.h264")!!.readBytes())
    private val others = AccessUnitSplitter().append(javaClass.getResourceAsStream("/delimiters.h264")!!.readBytes())

    private fun times(list: List<AccessUnit>, from: Int = 0) = list.mapIndexed { i, picture -> TimedPicture(picture, (from + i) * 20_000L) }

    @Test fun picturesTellTheirNumber() {
        val parameters = SequenceParameters.parse(pictures.first().nal(AccessUnit.SPS)!!)!!
        assertEquals(pictures.indices.map { it % 32 }, pictures.map { it.frameNumber(parameters) })
    }

    @Test fun theStreamBeginsWithTheIdrOrRightAfterItsNumber() {
        val opening = StreamOpening()
        val beginnings = pictures.map { opening.observe(it); opening.beginAt(it) }
        assertEquals(listOf(0, 1, 33), beginnings.indices.filter { beginnings[it] != null })
        val kept = opening.kept!!
        assertEquals(listOf(kept), beginnings[0])
        assertEquals(listOf(kept, pictures[33]), beginnings[33])
        // Without the message that x264 puts in it.
        assertEquals(listOf(7, 8, 5, 5, 5, 5), kept.nals.map { it.type })
        assertArrayEquals(pictures[0].slices(), kept.slices())
    }

    @Test fun whatWasKeptServesAStreamWithTheSameParameters() {
        val before = StreamOpening().also { it.observe(pictures[0]) }
        val opening = StreamOpening(AccessUnit.parse(before.kept!!.bytes))
        val beginnings = pictures.drop(10).map { opening.observe(it); opening.beginAt(it) }
        assertEquals(33 - 10, beginnings.indexOfFirst { it != null })
        assertArrayEquals(before.kept!!.bytes, beginnings[23]!!.first().bytes)
        // Other parameters, and what was kept is of no use.
        opening.observe(AccessUnit(others[0].bytes, others[0].nals.filter { it.type != AccessUnit.IDR_SLICE }))
        assertNull(opening.kept)
    }

    @Test fun withoutAnIdrTheStreamBeginsWithTheParameters() {
        val opening = StreamOpening()
        val first = pictures.drop(1).first { opening.observe(it); opening.beginAt(it) != null }
        assertTrue(first === pictures.drop(1).first { it.has(AccessUnit.SPS) })
    }

    @Test fun aRecordingBeginsWithAWholeImageAtAnyMoment() {
        val opening = StreamOpening()
        val preroll = Preroll(opening)
        for ((i, arrived) in times(pictures).withIndex()) {
            opening.observe(arrived.picture)
            preroll.observe(arrived)
            val beginning = preroll.begin()!!
            assertEquals(i + 1, beginning.size)
            assertArrayEquals(pictures[0].slices(), beginning[0].picture.slices())
            (1..i).forEach { assertEquals(pictures[it], beginning[it].picture) }
            // All in the instant before the last one, which keeps its time.
            assertEquals(List(i + 1) { arrived.timeUs - (i - it) * 1000 }, beginning.map { it.timeUs })
        }
    }

    @Test fun onlyTheLastStretchesAreKept() {
        val opening = StreamOpening()
        val preroll = Preroll(opening)
        // The same pictures again and again, without the IDR, as a long stream.
        val long = pictures.take(33) + List(5) { pictures.subList(1, 33) }.flatten()
        times(long).forEach { opening.observe(it.picture); preroll.observe(it) }
        assertEquals(1 + 32 + 32, preroll.begin()!!.size)
    }

    @Test fun inTheMiddleOfTheStreamTheRecordingWaitsForABeginning() {
        val opening = StreamOpening(StreamOpening().also { it.observe(pictures[0]) }.kept)
        val preroll = Preroll(opening)
        val sizes = times(pictures.drop(10), 10).map { opening.observe(it.picture); preroll.observe(it); preroll.begin()?.size }
        assertEquals(List(23) { null } + List(pictures.size - 33) { it + 2 }, sizes)
    }
}
