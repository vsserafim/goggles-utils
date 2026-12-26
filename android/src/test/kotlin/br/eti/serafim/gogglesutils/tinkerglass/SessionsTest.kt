package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.cable.CaboCaiu
import br.eti.serafim.gogglesutils.liveview.AccessUnitSplitter
import br.eti.serafim.gogglesutils.pcsim.VideoGravado
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.InterruptedIOException

/** VTX to PC Display and LiveView from Screen Cast, from the greeting to the end, against the simulated goggles. */
class SessionsTest {
    private val start = listOf("0000000109f0", "0000000167aa", "0000000168bb")

    /** An IDR and pictures that depend on it, of sizes that go over the frames of the link. Only ASCII in them. */
    private val pictures = List(12) { i ->
        val slice = if (i == 0) "0000000165" else "0000000141"
        // 0x7f begins a picture: the first bit is that of first_mb_in_slice.
        bytes(slice) + ByteArray(1 + i * 9_000) { 0x70 }
    }

    private fun transmit(goggles: SimulatedTinkerglass, frames: Int = 40): Pair<Throwable?, List<String>> {
        val log = ArrayList<String>()
        val failure = runCatching {
            Link(goggles, "9.9.9").use { link ->
                PcDisplay(link, log::add).transmit(VideoGravado(pictures, 200), 200, { goggles.video.size >= frames }, { _, _ -> log += "ready" }) { s, there ->
                    log += "${s.quadros} fps, ${there.ingles}"
                }
            }
        }.exceptionOrNull()
        assertTrue(goggles.closed)
        return failure to log
    }

    private fun watch(goggles: SimulatedTinkerglass, wanted: Int = Int.MAX_VALUE): Pair<Throwable?, List<ByteArray>> {
        val got = ArrayList<ByteArray>()
        val failure = runCatching {
            Link(goggles, "9.9.9").use { link -> ScreenCast(link, {}, got::add, onConnected = { }).run { got.size >= wanted } }
        }.exceptionOrNull()
        assertTrue(goggles.closed)
        return failure to got
    }

    @Test
    fun `the video reaches PC Display whole, and it is told to end`() {
        val goggles = SimulatedTinkerglass()
        val (failure, log) = transmit(goggles)
        assertEquals(null, failure)
        assertEquals(listOf("hello", "start pcdisplay", "open the channel", "signal", "configure", "signal", "end"), goggles.asked)
        goggles.video.forEachIndexed { i, (idr, unit) ->
            assertArrayEquals("frame $i", pictures[i % pictures.size], unit)
            assertEquals("frame $i", i % pictures.size == 0, idr)
        }
        assertTrue("$log", "ready" in log)
        assertTrue("$log", log.any { it.startsWith("the goggles showed ") && it.endsWith("and lost 2") })
    }

    @Test
    fun `every second tells what the goggles did`() {
        val (failure, log) = transmit(SimulatedTinkerglass(), frames = 230)
        assertEquals(null, failure)
        assertTrue("$log", log.any { "decoded in 2.5 ms" in it && "from sending to screen 1" in it && "2 lost" in it })
    }

    @Test
    fun `no frame needs an empty packet after it`() {
        val goggles = SimulatedTinkerglass()
        Link(goggles, "9.9.9").use { link ->
            link.greet { false }
            link.open(PcDisplay.MOD, { false }) {}
            // Records of one field, whose sizes fall on the end of a packet somewhere.
            for (n in 1..1_600) link.send(RecordSplitter.record(ProtoWriter().bytes(9, ByteArray(n)).toByteArray()))
        }
        assertEquals(emptyList<Int>(), goggles.sizes.filter { it % 512 == 0 })
    }

    @Test
    fun `closing it on the goggles ends the transmission for good`() {
        val (failure, _) = transmit(SimulatedTinkerglass(closesAtFrame = 10))
        assertTrue("$failure", failure is ClosedOnGoggles)
    }

    @Test
    fun `the cable coming out is worth another try`() {
        val goggles = SimulatedTinkerglass()
        val failure = runCatching {
            Link(goggles, "9.9.9").use { link ->
                PcDisplay(link) {}.transmit(VideoGravado(pictures, 200), 200, { if (goggles.video.size > 10) goggles.unplugged = true; false }, { _, _ -> }) { _, _ -> }
            }
        }.exceptionOrNull()
        assertTrue("$failure", failure is CaboCaiu)
        assertTrue(goggles.closed)
    }

    @Test
    fun `what the goggles lack is not worth another try, and says what to do`() {
        val none = transmit(SimulatedTinkerglass(startCode = 3)).first
        assertTrue("$none", none is Refused)
        assertEquals("the goggles do not have PC Display: install it from the Tinkerglass page", none!!.message)
        assertEquals("Screen Cast did not open on the goggles: no app", watch(SimulatedTinkerglass(startCode = 7)).first!!.message)
        val starting = transmit(SimulatedTinkerglass(startCode = 4)).first
        assertTrue("$starting", starting is LinkDropped)
    }

    @Test
    fun `another protocol says which side to update`() {
        assertEquals(
            "Tinkerglass 0.5.0 on the goggles speaks protocol 3, and Goggles Utils speaks 2: update Goggles Utils",
            transmit(SimulatedTinkerglass(protocol = 3)).first!!.message,
        )
        assertEquals(
            "PC Display on the goggles speaks protocol 3, and Goggles Utils speaks 4: update PC Display",
            transmit(SimulatedTinkerglass(modProtocol = 3)).first!!.message,
        )
        assertEquals(
            "Screen Cast on the goggles speaks protocol 6, and Goggles Utils speaks 5: update Goggles Utils",
            watch(SimulatedTinkerglass(modProtocol = 6)).first!!.message,
        )
    }

    @Test
    fun `without a greeting back, it is tried again`() {
        val failure = watch(SimulatedTinkerglass(greets = false)).first
        assertTrue("$failure", failure is LinkDropped)
    }

    @Test
    fun `asking to stop while it opens is not a failure of the goggles`() {
        val goggles = SimulatedTinkerglass(greets = false)
        val failure = runCatching { Link(goggles, "9.9.9").use { ScreenCast(it, {}, {}, {}).run { true } } }.exceptionOrNull()
        assertTrue("$failure", failure is InterruptedIOException)
    }

    @Test
    fun `each picture of Screen Cast is whole as soon as it arrives`() {
        for (readSize in listOf(LinkPipe.READ_SIZE, 100)) {
            val sent = pictures.mapIndexed { i, p -> if (i == 0) start.map(::bytes).reduce(ByteArray::plus) + p else p }
            val goggles = SimulatedTinkerglass(units = sent, readSize = readSize)
            val (failure, got) = watch(goggles, wanted = sent.size)
            assertEquals(null, failure)
            // The goggles close the channel after the QUIT, and the app may ask for it before hearing of it.
            assertEquals(listOf("hello", "start screencast", "open the channel", "HELO", "QUIT"), goggles.asked - "close the channel")
            val splitter = AccessUnitSplitter()
            got.forEachIndexed { i, chunk ->
                val picture = splitter.append(chunk).single()
                val slices = sent[i].copyOfRange(sent[i].size - pictures[i].size, sent[i].size)
                assertArrayEquals("picture $i", slices, picture.slices())
            }
        }
    }

    @Test
    fun `the way Screen Cast ends says whether to insist`() {
        val closed = watch(SimulatedTinkerglass(units = pictures, ends = "the bridge was stopped")).first
        assertTrue("$closed", closed is ClosedOnGoggles)
        val after = watch(SimulatedTinkerglass(units = pictures, ends = "the encoder stopped")).first
        assertTrue("$after", after is LinkDropped)
        val before = watch(SimulatedTinkerglass(ends = "no encoder")).first
        assertTrue("$before", before is Refused)
        assertFalse(before is CaboCaiu)
        assertEquals("Screen Cast stopped on the goggles: no encoder", before!!.message)
    }
}
