package br.eti.serafim.gogglesutils.liveview

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

/**
 * Two streams made by x264, 60 pictures of 320x180 each: slices.h264 has four slices per
 * picture, intra refresh and no delimiters; delimiters.h264 has one slice and access unit
 * delimiters. The .sizes files are the packet sizes ffprobe gives for them.
 */
class H264Test {
    private fun resource(name: String) = javaClass.getResourceAsStream("/$name")!!.readBytes()

    private fun sizes(name: String) = resource(name).decodeToString().trim().lines().map { it.toInt() }

    private fun check(stream: String, chunks: (ByteArray) -> List<ByteArray>): List<AccessUnit> {
        val bytes = resource("$stream.h264")
        val splitter = AccessUnitSplitter()
        val pictures = chunks(bytes).flatMap(splitter::append)
        // The last picture stays inside, waiting for the next one.
        assertEquals(sizes("$stream.sizes").dropLast(1), pictures.map { it.bytes.size })
        val joined = pictures.fold(ByteArray(0)) { all, picture -> all + picture.bytes }
        assertArrayEquals(bytes.copyOf(joined.size), joined)
        return pictures
    }

    @Test fun picturesMatchFfprobeWhateverTheChunks() {
        for (stream in listOf("slices", "delimiters")) {
            check(stream) { listOf(it) }
            check(stream) { bytes -> bytes.asList().chunked(1).map { it.toByteArray() } }
            check(stream) { bytes ->
                val random = Random(3)
                val chunks = ArrayList<ByteArray>()
                var at = 0
                while (at < bytes.size) {
                    val end = minOf(bytes.size, at + random.nextInt(1, 3000))
                    chunks.add(bytes.copyOfRange(at, end))
                    at = end
                }
                chunks
            }
        }
    }

    @Test fun nalUnitsCoverThePicture() = check("slices") { listOf(it) }.forEach { picture ->
        assertEquals(picture.bytes.size, picture.nals.sumOf { it.length })
        assertEquals(4, picture.nals.count { it.type == 1 || it.type == 5 })
    }

    @Test fun bytesBeforeTheFirstStartCodeAreDropped() {
        val pictures = AccessUnitSplitter().append(hex("1122334455") + resource("delimiters.h264"))
        assertEquals(sizes("delimiters.sizes").first(), pictures.first().bytes.size)
    }

    @Test fun chunkThatBeginsAPictureIsRecognized() {
        val pictures = check("slices") { listOf(it) }
        assertTrue(pictures.all { AccessUnitSplitter.beginsPicture(it.bytes) })
        val secondSlice = pictures[5].nals[1].offset
        assertFalse(AccessUnitSplitter.beginsPicture(pictures[5].bytes.copyOfRange(secondSlice, secondSlice + 50)))
        assertFalse(AccessUnitSplitter.beginsPicture(pictures[5].bytes.copyOfRange(9, 60)))
        assertFalse(AccessUnitSplitter.beginsPicture(ByteArray(3)))
    }

    @Test fun parametersMatchFfprobe() {
        fun read(stream: String) = SequenceParameters.parse(check(stream) { listOf(it) }.first().nal(AccessUnit.SPS)!!)!!
        assertEquals("320x180, profile 100, level 2.1, 1 reference frame(s)", read("slices").toString())
        assertEquals("320x180, profile 66, level 2.1, 1 reference frame(s)", read("delimiters").toString())
        assertEquals(
            "1920x1080, profile 100, level 4.2, 4 reference frame(s)",
            SequenceParameters.parse(hex("000000016764002aacd940780227e5c044000003000400000301e03c60c658")).toString(),
        )
        // Interlaced: the height counts pairs of macroblock rows.
        assertEquals(
            "1440x1080, profile 100, level 6.2, 4 reference frame(s)",
            SequenceParameters.parse(hex("000000016764003eacd9405a044fde0220000003002000000f03e3c7b2c0")).toString(),
        )
    }

    @Test fun malformedParametersGiveNothing() {
        val whole = hex("000000016764002aacd940780227e5c044")
        for (length in 5..12) assertNull(SequenceParameters.parse(whole.copyOf(length)))
        val random = Random(5)
        repeat(5_000) { SequenceParameters.parse(hex("0000000167") + random.nextBytes(random.nextInt(0, 40))) }
    }
}
