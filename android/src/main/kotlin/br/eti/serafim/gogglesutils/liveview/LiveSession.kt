package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.cable.CablePipe
import br.eti.serafim.gogglesutils.cable.NetworkLink
import java.util.Locale

/**
 * The LiveView over an open cable, which it closes, up to complete H.264 units. When the video
 * does not come, or stops, it asks for it again in a new session, which is what brings it
 * back after the sharing is turned on at the goggles.
 *
 * @param missingMs how long a session waits for its first video.
 */
class LiveSession(
    private val cable: CablePipe,
    private val log: (String) -> Unit,
    private val onVideo: (ByteArray) -> Unit,
    private val onConnected: () -> Unit = {},
    private val missingMs: Long = 6_000,
) {
    private val statistics = ReceptionStatistics()
    private var explained = false

    /** Runs on the calling thread until stopped answers true or the USB fails. */
    fun run(stopped: () -> Boolean) = NetworkLink(cable, log).use { link ->
        link.abrir(stopped)
        val udp = GogglesUdp(link)
        while (!stopped()) receive(udp, stopped)
    }

    /** One session, until the video is missing for too long. */
    private fun receive(udp: GogglesUdp, stopped: () -> Boolean) {
        val protocol = LiveProtocol()
        val handshake = protocol.createHandshake()
        var confirmed = false
        var started = false
        var lastHandshake: Long? = null
        var lastVideo = System.nanoTime()
        // What comes besides the video, by type and size: the only clue when no video comes.
        val others = LinkedHashMap<String, Int>()
        while (!stopped()) {
            val now = System.nanoTime()
            if (now - lastVideo > if (started) STOPPED_NS else missingMs * 1_000_000) {
                if (started) log("The video stopped arriving. New LiveView session.") else explain(confirmed, others)
                return
            }
            if (!started && lastHandshake.let { it == null || now - it >= HANDSHAKE_RETRY_NS }) {
                udp.send(handshake)
                lastHandshake = now
            }
            for (datagram in udp.receive(READ_TIMEOUT_MS)) {
                if (!started && datagram.size > 6) others.merge("type ${datagram.u8(6)} with ${datagram.size} bytes", 1, Int::plus)
                val result = protocol.accept(datagram)
                if (result.handshakeConfirmed && !confirmed) {
                    confirmed = true
                    if (!explained) log("LiveView session confirmed by the goggles.")
                    onConnected()
                }
                result.acknowledgement?.let(udp::send)
                statistics.datagram()
                val video = result.video ?: continue
                if (!started) {
                    started = true
                    explained = false
                    log("First video received.")
                }
                lastVideo = now
                statistics.unit(video.size)
                onVideo(video)
            }
            if (started) statistics.report(protocol.incompleteUnits)
        }
    }

    /** Once, and not again for each new session that ends the same way. */
    private fun explain(confirmed: Boolean, others: Map<String, Int>) {
        if (explained) return
        explained = true
        log(if (confirmed) "The goggles confirmed the session and sent no video." else "The goggles did not confirm the LiveView session.")
        if (others.isNotEmpty()) log("Datagrams received: ${others.entries.joinToString { "${it.value} of ${it.key}" }}.")
        log("The app asks for the video again until it comes.")
    }

    /** What arrived since the last report. */
    private inner class ReceptionStatistics {
        private var since = System.nanoTime()
        private var datagrams = 0
        private var units = 0
        private var unitBytes = 0L

        fun datagram() { datagrams++ }

        fun unit(size: Int) { units++; unitBytes += size }

        fun report(incompleteUnits: Int) {
            val seconds = (System.nanoTime() - since) / 1e9
            if (seconds < REPORT_SECONDS) return
            log("Reception: %.1f Mb/s, %.0f units/s, %.0f datagrams/s; %d incomplete units so far.".format(Locale.ROOT,
                unitBytes * 8 / seconds / 1e6, units / seconds, datagrams / seconds, incompleteUnits))
            since = System.nanoTime()
            datagrams = 0; units = 0; unitBytes = 0
        }
    }

    private companion object {
        const val READ_TIMEOUT_MS = 100
        const val HANDSHAKE_RETRY_NS = 1_000_000_000L
        const val STOPPED_NS = 2_000_000_000L
        const val REPORT_SECONDS = 10
    }
}
