package br.eti.serafim.gogglesutils.liveview

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Test

/** The cases of ProtocolTests.cs, from the MIT versions of knpuma/goggle-3-liveview, with the same bytes. */
class LiveProtocolTest {
    private val session = 0xdd3a

    private fun packet(part: Int = 0, count: Int = 1, sequence: Int = 0x1000, payload: ByteArray = hex("0000000165")): ByteArray {
        val bytes = ByteArray(20 + payload.size)
        bytes.putLe16(0, bytes.size or 0x8000)
        bytes.putLe16(2, session)
        bytes.putLe16(4, sequence)
        bytes[6] = 2
        bytes[7] = LiveProtocol.headerXor(bytes)
        bytes[17] = (count or ((part and 1) shl 7)).toByte()
        bytes[18] = (part shr 1).toByte()
        bytes[19] = (part shr 9).toByte()
        payload.copyInto(bytes, 20)
        return bytes
    }

    @Test fun handshakeMatchesTheOtherReceivers() = assertArrayEquals(
        hex("30803ADD00000057D0E964006400C0051400000A0064006400C005140000640014006400C00514000064000101040A02"),
        LiveProtocol(session).createHandshake(),
    )

    @Test fun singlePartGivesVideoAndAck() {
        val result = LiveProtocol(session).accept(packet())
        assertArrayEquals(hex("0000000165"), result.video)
        // Byte for byte what LiveProtocol.cs sends for this packet.
        val ack = result.acknowledgement!!
        assertEquals(30, ack.size)
        assertEquals(4, ack[6].toInt())
        assertEquals(session, ack.le16(2))
        assertEquals(0x1000, ack.le16(8))
        assertEquals(0x1000, ack.le16(10))
        assertArrayEquals(hex("0000d0e9d0e90000d0e9d8e9000000000000"), ack.copyOfRange(12, 30))
        assertEquals(LiveProtocol.headerXor(ack), ack[7])
    }

    @Test fun partsAreReorderedAndDuplicatesIgnored() {
        val protocol = LiveProtocol(session)
        val last = packet(1, 2, 0x1008, hex("0304"))
        assertNull(protocol.accept(last).video)
        assertNull(protocol.accept(last).video)
        assertArrayEquals(hex("01020304"), protocol.accept(packet(0, 2, 0x1000, hex("0102"))).video)
        val repeated = protocol.accept(last)
        assertNull(repeated.video)
        assertNotNull(repeated.acknowledgement)
    }

    @Test fun unitCrossesTheSequenceWrap() {
        val protocol = LiveProtocol(session)
        assertNull(protocol.accept(packet(0, 2, 0xfff8, hex("01"))).video)
        assertArrayEquals(hex("0102"), protocol.accept(packet(1, 2, 0, hex("02"))).video)
    }

    @Test fun corruptedHeaderIsRejected() = listOf(0, 2, 7).forEach { offset ->
        val bytes = packet()
        bytes[offset] = (bytes[offset].toInt() xor 1).toByte()
        assertNull(LiveProtocol(session).accept(bytes).video)
    }

    @Test fun invalidPartsAreRejected() {
        val protocol = LiveProtocol(session)
        assertNull(protocol.accept(packet(1, 1)).video)
        assertNull(protocol.accept(packet(0, 0)).video)
        assertNull(protocol.accept(ByteArray(3)).video)
    }

    @Test fun evictedUnitsAreNotEmittedIncomplete() {
        val protocol = LiveProtocol(session)
        for (i in 0 until 50) assertNull(protocol.accept(packet(0, 2, i * 16, hex("01"))).video)
        assertEquals(50 - 32, protocol.incompleteUnits)
        assertNull(protocol.accept(packet(1, 2, 8, hex("02"))).video)
    }
}
