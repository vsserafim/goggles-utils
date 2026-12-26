package br.eti.serafim.gogglesutils.tinkerglass

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

/** Byte by byte, with the same messages as the self-test of the Windows program. */
class MessagesTest {
    private fun fromPcDisplay(record: String) = bytes(record).let { FromPcDisplay.parse(it, 4, it.size) }
    private fun fromScreenCast(record: String) = bytes(record).let { FromScreenCast.parse(it, 0, it.size) }

    @Test
    fun `what goes to PC Display`() {
        assertEquals("000000060a01318a0400", hex(PcDisplay.configure(1)))
        assertEquals("000000079a030408c0843d", hex(PcDisplay.ping(1_000_000)))
        assertEquals("00000005a203020802", hex(PcDisplay.end()))
        assertEquals("0000001092030d08c0843d180122050000000165", hex(PcDisplay.video(1_000_000, true, bytes("0000000165"))))
    }

    @Test
    fun `what comes from PC Display`() {
        val info = fromPcDisplay("00000010da030d080410800f18b808200230ed02") as FromPcDisplay.Info
        assertEquals(listOf(4, 1920, 1080), listOf(info.version, info.width, info.height))
        val pong = fromPcDisplay("0000000cca030908c0843d10c096b102") as FromPcDisplay.Pong
        assertEquals(listOf(1_000_000L, 5_000_000L), listOf(pong.sentUs, pong.gogglesUs))
        val shown = fromPcDisplay("0000001ad2031708c0843d10a89eb10218d0e4b102208c15280530013803") as FromPcDisplay.Shown
        assertEquals(listOf(1_000_000L, 5_010_000L), listOf(shown.sentUs, shown.gogglesUs))
        assertEquals(listOf(2_700, 3), listOf(shown.decodeUs, shown.lost))
        assertEquals(0, (fromPcDisplay("000000060a0131920400") as FromPcDisplay.Configured).status)
        assertEquals(3, (fromPcDisplay("000000080a01319204021003") as FromPcDisplay.Configured).status)
        assertEquals("oi", (fromPcDisplay("000000078202040a026f69") as FromPcDisplay.Line).text)
        assertNull(fromPcDisplay("000000030a0131"))
    }

    @Test
    fun `what goes to Screen Cast`() {
        assertEquals("0000001848454c4f0000000501020304000000010000000000000000", hex(ScreenCast.hello(0x01020304)))
        assertEquals("0000000451554954", hex(ScreenCast.QUIT))
    }

    @Test
    fun `what comes from Screen Cast`() {
        val info = fromScreenCast("494e464f 00000005 01020304 00000780 00000438 00000000 00000001 00000001") as FromScreenCast.Info
        assertEquals(listOf(5, 0x01020304), listOf(info.version, info.session))
        val video = fromScreenCast("4652414d 00000000000f4240 00000007 0000000165") as FromScreenCast.Video
        assertEquals("0000000165", hex(video.unit))
        assertEquals("fim", (fromScreenCast("444f4e45 66696d") as FromScreenCast.Done).reason)
        val stats = ByteArray(56).also { "STAT".toByteArray().copyInto(it); it[27] = 9 }
        assertEquals(9, (FromScreenCast.parse(stats, 0, stats.size) as FromScreenCast.Stats).dropped)
        assertNull("cut short", fromScreenCast("4652414d 00000000000f4240 00000007"))
        assertNull(fromScreenCast("4142"))
    }

    @Test
    fun `the frames of the link come out whole, whatever the pieces`() {
        val all = bytes("5401000001000000 41  5401030101000000 58  5401030002000000 4243")
        for (piece in 1..all.size) {
            val splitter = FrameSplitter()
            val frames = ArrayList<String>()
            for (part in all.asList().chunked(piece)) {
                splitter.add(part.toByteArray(), part.size)
                while (true) {
                    val f = splitter.next() ?: break
                    frames += "${f.channel} ${hex(f.bytes)}"
                }
            }
            // The one in the middle is of a kind that is not known.
            assertEquals("in pieces of $piece", listOf("0 41", "3 4243"), frames)
        }
    }

    @Test
    fun `what is left from another conversation is dropped`() {
        val splitter = FrameSplitter()
        for (rest in listOf("0102030405", "5402", "54010000ffffffff00")) {
            splitter.add(bytes(rest), bytes(rest).size)
            assertNull(splitter.next())
            val good = bytes("540100000100000041")
            splitter.add(good, good.size)
            assertEquals("after $rest", "41", splitter.next()?.let { hex(it.bytes) })
        }
    }

    @Test
    fun `records larger than the first room are put together`() {
        val large = ByteArray(300_000) { (it * 7).toByte() }
        val splitter = RecordSplitter(1 shl 20)
        val got = ArrayList<ByteArray>()
        for (part in (RecordSplitter.record(large) + RecordSplitter.record(byteArrayOf(1), byteArrayOf(2))).asList().chunked(65_536)) {
            assertTrue(splitter.add(part.toByteArray()) { b, from, to -> got += b.copyOfRange(from, to) })
        }
        assertArrayEquals(large, got[0])
        assertEquals("0102", hex(got[1]))
        assertFalse("an empty record", splitter.add(ByteArray(4)) { _, _, _ -> })
        assertFalse("one too large", RecordSplitter(8).add(bytes("00000009")) { _, _, _ -> })
    }

    @Test
    fun `a message cut short does not break the reading`() {
        val whole = bytes("0a0908021205302e352e30")
        for (n in whole.indices) {
            val m = ProtoReader(whole.copyOf(n))
            while (m.next()) { val inside = m.inside(); while (inside.next()) { } }
        }
    }

    @Test
    fun `an IDR is told from the other pictures`() {
        assertTrue(PcDisplay.decodesAlone(bytes("0000000109f0 0000000167aa 0000000168bb 0000000165cc")))
        assertTrue(PcDisplay.decodesAlone(bytes("00000165")))
        assertFalse(PcDisplay.decodesAlone(bytes("0000000109f0 0000000141cc 00000165")))
        assertFalse(PcDisplay.decodesAlone(ByteArray(2)))
    }

    @Test
    fun `the clock of the goggles comes from the fastest signal`() {
        val stats = DisplayStats()
        stats.take(1_000_000)
        assertEquals("no frame on the screen of the goggles", stats.take(1_500_000).ingles)
        stats.pong(FromPcDisplay.Pong(1_000_000, 5_070_000), 1_080_000)
        stats.pong(FromPcDisplay.Pong(2_000_000, 6_001_000), 2_002_000)
        repeat(100) { i ->
            val sent = 2_000_000L + i * 10_000
            stats.shown(FromPcDisplay.Shown(sent, sent + 4_000_000 + (if (i == 50) 20_000 else 12_000), 2_700, if (i < 90) 0 else 3))
        }
        assertEquals(
            "on the goggles, 100.0 fps, decoded in 2.7 ms, from sending to screen 12.0 ms, worst 20.0 ms, 3 lost",
            stats.take(2_500_000).ingles,
        )
        assertEquals(100, stats.shown)
    }
}
