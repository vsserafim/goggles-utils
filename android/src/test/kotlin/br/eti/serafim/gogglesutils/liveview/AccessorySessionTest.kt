package br.eti.serafim.gogglesutils.liveview

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

/** The path of a phone that is an accessory of the goggles, and its two formats. */
class AccessorySessionTest {
    // From a capture of real Goggles 3 and a phone, published by the third-eye project.
    private val firstRequest = "551b0475023c00004000881700002300415050000000000002b4df"
    private val secondRequest = "551d04df023c01004000881d000100000000010700312e32312e31c362"

    @Test fun dumlIsWhatTheGogglesAndDjiFlyExchange() {
        val parsed = Duml.parse(hex(firstRequest))!!
        assertEquals(0x02, parsed.source)
        assertEquals(0x3c, parsed.destination)
        assertEquals(0x88, parsed.id)
        assertTrue(parsed.wantsReply)
        assertArrayEquals(hex(firstRequest), parsed.toBytes())
        assertArrayEquals(hex("550e04660203568a80038f00eda1"), Duml(0x03, 0x02, 0x8a56, 0x40, 0x03, 0x8f, ByteArray(1)).reply(ByteArray(1)).toBytes())
    }

    @Test fun damagedDumlIsRefused() {
        val message = hex(secondRequest)
        for (i in message.indices) {
            assertNull(Duml.parse(message.copyOf().also { it[i] = (it[i] + 1).toByte() }))
            assertNull(Duml.parse(message.copyOf(i)))
        }
    }

    @Test fun packetsComeOutHoweverTheTransfersAreCut() {
        val sent = List(40) { Random(it).nextBytes(it * 211) }
        val stream = sent.flatMapIndexed { i, bytes -> LogicLinkReader.packet(LogicLinkReader.CONTROL + i % 2, bytes).asList() }.toByteArray()
        for (size in listOf(1, 7, 512, 4104, stream.size)) {
            val reader = LogicLinkReader()
            val packets = stream.asList().chunked(size).flatMap { reader.accept(it.toByteArray()) }
            assertEquals(sent.size, packets.size)
            packets.forEachIndexed { i, packet ->
                assertEquals(LogicLinkReader.CONTROL + i % 2, packet.channel)
                assertArrayEquals(sent[i], packet.payload)
            }
            assertEquals(0L, reader.skippedBytes)
        }
    }

    @Test fun theTunnelIsFoundAgainAfterALoss() {
        val reader = LogicLinkReader()
        assertEquals(0, reader.accept(ByteArray(100) { 0x55 }).size)
        val packets = reader.accept(LogicLinkReader.packet(LogicLinkReader.VIDEO, hex("010203")))
        assertArrayEquals(hex("010203"), packets.single().payload)
        assertEquals(100L, reader.skippedBytes)
    }

    @Test fun videoComesAfterRegistering() {
        val units = List(300) { Random(it).nextBytes(1 + it * 97) }
        // The first registration is lost, so the session has to insist.
        val goggles = SimulatedAccessory(units.asSequence(), ignoredRegistrations = 1)
        val received = ArrayList<ByteArray>()
        val log = ArrayList<String>()
        val total = units.sumOf { it.size }
        val deadline = System.nanoTime() + 20_000_000_000L
        AccessorySession(goggles, log::add, received::add).run { received.sumOf { it.size } >= total || System.nanoTime() > deadline }
        assertArrayEquals(units.reduce(ByteArray::plus), received.reduce(ByteArray::plus))
        assertEquals(log.toString(), listOf("The goggles introduced themselves as ZV902.", "Registration answered by the goggles: 18 00 00 00.", "First video received."), log)
        assertEquals("the goggles ask and the app answers", (0 until goggles.questions).toSet(), goggles.replies.keys)
    }
}
