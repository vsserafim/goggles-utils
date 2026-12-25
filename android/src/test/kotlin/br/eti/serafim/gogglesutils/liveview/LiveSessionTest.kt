package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.cable.CablePipe
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import br.eti.serafim.gogglesutils.cable.NetworkLink
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import kotlin.random.Random

/** The whole path from the USB transfers to the H.264 units, against the simulated goggles. */
class LiveSessionTest {
    private val units = List(300) { Random(it).nextBytes(1 + it * 97) }

    private fun receiveAll(goggles: SimulatedGoggles): Pair<List<ByteArray>, List<String>> {
        val received = ArrayList<ByteArray>()
        val log = ArrayList<String>()
        val deadline = System.nanoTime() + 20_000_000_000L
        LiveSession(goggles, log::add, received::add).run { received.size == units.size || System.nanoTime() > deadline }
        return received to log
    }

    private fun check(goggles: SimulatedGoggles) {
        val (received, log) = receiveAll(goggles)
        assertEquals(units.size, received.size)
        units.zip(received).forEach { (sent, got) -> assertArrayEquals(sent, got) }
        assertEquals(units.size, goggles.acknowledgements)
        assertTrue(goggles.halted)
        assertTrue(goggles.closed)
        assertTrue(log.toString(), log.any { "session confirmed" in it })
    }

    @Test fun everyUnitArrivesWhole() = check(SimulatedGoggles(units.asSequence()))

    @Test fun packetsTogetherInOneTransferArriveToo() = check(SimulatedGoggles(units.asSequence(), packetsPerTransfer = 8))

    @Test fun arpRequestIsAnsweredDuringTheStream() {
        lateinit var goggles: SimulatedGoggles
        goggles = SimulatedGoggles(units.asSequence().onEachIndexed { i, _ -> if (i == 100) goggles.askForHost() })
        receiveAll(goggles)
        // One right after the goggles are found, and the one they asked for.
        assertEquals(2, goggles.arpReplies)
    }

    @Test fun videoIsAskedForInNewSessionsUntilItComes() {
        val goggles = SimulatedGoggles(units.asSequence(), silentSessions = 2)
        val received = ArrayList<ByteArray>()
        val log = ArrayList<String>()
        var connections = 0
        val deadline = System.nanoTime() + 20_000_000_000L
        LiveSession(goggles, log::add, received::add, { connections++ }, missingMs = 50)
            .run { received.size == units.size || System.nanoTime() > deadline }
        assertEquals(units.size, received.size)
        assertEquals(3, goggles.sessions)
        assertEquals(3, connections)
        assertEquals("only said once", 1, log.count { "sent no video" in it })
    }

    @Test fun silentGogglesEndTheSessionWithAReason() {
        val cable = Silent()
        val failure = runCatching { LiveSession(cable, {}, {}).run { false } }.exceptionOrNull()
        assertEquals("RNDIS did not start", failure!!.message)
        assertEquals("what the screen says", R.string.rndis_not_started, (failure as CaboCaiu).texto.id)
        assertTrue(cable.closed)
    }

    @Test fun malformedTransfersAreDropped() {
        // Garbage, and packets whose lengths point outside the transfer.
        val random = Random(7)
        repeat(20_000) { round ->
            val transfer = random.nextBytes(random.nextInt(0, 200))
            if (transfer.size >= 44) {
                transfer.putLe32(0, 1)
                if (round % 2 == 0) transfer.putLe32(4, transfer.size)
                if (round % 4 == 0) transfer.putLe32(8, 36)
                if (round % 8 == 0) transfer.putLe32(12, transfer.size - 44)
                // And frames that look like a datagram of the goggles, with random lengths inside.
                if (round % 16 == 0 && transfer.size >= 44 + 38) {
                    transfer.putBe16(44 + 12, 0x0800)
                    transfer[44 + 14] = (0x40 or random.nextInt(16)).toByte()
                    transfer.putBe16(44 + 20, 0)
                    transfer[44 + 23] = 17
                    hex("c0a83c02c0a83c01").copyInto(transfer, 44 + 26)
                    transfer.putBe16(44 + 34, 9003)
                    transfer.putBe16(44 + 36, 12346)
                }
            }
            val cable = object : Silent() {
                override fun ler(destino: ByteArray, prazoMs: Int): Int { transfer.copyInto(destino); return transfer.size }
            }
            GogglesUdp(NetworkLink(cable)).receive(1)
        }
    }

    /** A cable with nobody at the other end. */
    private open class Silent : CablePipe {
        var closed = false
        override fun mandarControle(mensagem: ByteArray) = Unit
        override fun lerControle(destino: ByteArray) = 0
        override fun escrever(b: ByteArray, n: Int) = Unit
        override fun ler(destino: ByteArray, prazoMs: Int) = 0
        override fun close() { closed = true }
    }
}
