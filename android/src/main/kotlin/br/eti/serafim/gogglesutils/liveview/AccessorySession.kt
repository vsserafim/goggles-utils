package br.eti.serafim.gogglesutils.liveview

import java.util.Locale

/**
 * One LiveView session over an open accessory, the way the goggles talk to DJI Fly. They
 * send the video, a plain H.264 stream, once an app registers, and then ask now and then
 * whether it is still there.
 */
class AccessorySession(
    private val pipe: AccessoryPipe,
    private val log: (String) -> Unit,
    private val onVideo: (ByteArray) -> Unit,
    private val onConnected: () -> Unit = {},
) {
    private val link = LogicLinkReader()
    private val statistics = Statistics()
    private val modules = HashSet<String>()
    private var sequence = 0
    private var registrations = 0
    private var accepted = false
    private var lastVideo: Long? = null

    /** Runs on the calling thread until stopped answers true or the cable fails. */
    fun run(stopped: () -> Boolean) {
        val opened = System.nanoTime()
        var lastRegistration = 0L
        var explained = false
        while (!stopped()) {
            val now = System.nanoTime()
            val silent = lastVideo?.let { now - it > SILENCE_NS } ?: true
            if (silent && (registrations == 0 || now - lastRegistration > RETRY_NS)) { register(); lastRegistration = now }
            if (!explained && lastVideo == null && now - opened > EXPLAIN_NS) { explained = true; explainSilence() }
            pipe.read(READ_TIMEOUT_MS)?.let { link.accept(it).forEach(::accept) }
            statistics.report()
        }
    }

    private fun accept(packet: LogicLinkReader.Packet) {
        if (packet.channel == LogicLinkReader.VIDEO) {
            if (lastVideo == null) log("First video received.")
            lastVideo = System.nanoTime()
            statistics.video(packet.payload.size)
            onVideo(packet.payload)
            return
        }
        val message = Duml.parse(packet.payload)
        statistics.control(valid = message != null)
        if (message == null) return
        if (message.set == GENERAL && message.id == REGISTRATION && message.isResponse && !accepted) {
            accepted = true
            onConnected()
            log("Registration answered by the goggles: ${message.payload.joinToString(" ") { "%02x".format(it) }}.")
        }
        if (message.set == GENERAL && message.id == IDENTITY && !message.isResponse) introduce(message)
        if (message.wantsReply) send(packet.channel, message.reply(answer(message)))
    }

    /** Two requests: the app's name, and the version of DJI Fly this one stands for. */
    private fun register() {
        registrations++
        for (request in listOf(NAME, VERSION)) {
            send(LogicLinkReader.CONTROL, Duml(APP, LINK, sequence++, Duml.REQUEST, GENERAL, REGISTRATION, request))
        }
    }

    /** What DJI Fly answers; every request without a content of its own gets just "no error". */
    private fun answer(request: Duml): ByteArray = when {
        request.set == GENERAL && request.id == IDENTITY -> APP_IDENTITY
        request.set == GENERAL && request.id == REGISTRATION && request.payload.firstOrNull() == ARE_YOU_THERE -> STILL_HERE
        else -> byteArrayOf(0)
    }

    private fun send(channel: Int, message: Duml) = pipe.write(LogicLinkReader.packet(channel, message.toBytes()))

    private fun introduce(message: Duml) {
        val name = message.payload.take(32).takeWhile { it in 0x21..0x7e }.joinToString("") { it.toInt().toChar().toString() }
        if (name.isNotEmpty() && modules.add(name)) log("The goggles introduced themselves as $name.")
    }

    private fun explainSilence() = log(
        when {
            accepted -> "The goggles accepted the registration and sent no video. The image only comes with the view of the drone open, and not with the album or Real View."
            statistics.anything -> "The goggles talk to the app, but did not answer the registration."
            else -> "The goggles sent nothing over the cable."
        },
    )

    private inner class Statistics {
        private var since = System.nanoTime()
        private var packets = 0
        private var videoBytes = 0L
        private var messages = 0
        private var invalid = 0
        var anything = false; private set

        fun video(size: Int) { packets++; videoBytes += size; anything = true }

        fun control(valid: Boolean) { if (valid) messages++ else invalid++; anything = true }

        fun report() {
            val seconds = (System.nanoTime() - since) / 1e9
            if (seconds < 10) return
            log("Reception: %.1f Mb/s, %.0f video packets/s, %.0f messages/s, %d invalid; %d registrations and %d bytes out of place so far.".format(Locale.ROOT,
                videoBytes * 8 / seconds / 1e6, packets / seconds, messages / seconds, invalid, registrations, link.skippedBytes))
            since = System.nanoTime()
            packets = 0; videoBytes = 0; messages = 0; invalid = 0
        }
    }

    private companion object {
        const val READ_TIMEOUT_MS = 100
        const val RETRY_NS = 1_000_000_000L
        const val SILENCE_NS = 2_000_000_000L
        const val EXPLAIN_NS = 6_000_000_000L

        const val APP = 0x02
        const val LINK = 0x3c
        const val GENERAL = 0x00
        const val IDENTITY = 0x81
        const val REGISTRATION = 0x88
        const val ARE_YOU_THERE: Byte = 0x19

        // As DJI Fly sends them in the captures of the third-eye project. What most of the
        // fields mean is not known; the text in them is "APP" and "1.21.1".
        val NAME = hex("17 0000 2300 4150500000000000 02")
        val VERSION = hex("1d 00 01000000 0001 0700 312e32312e31")
        val STILL_HERE = hex("1a 00000000")
        val APP_IDENTITY = ByteArray(64).apply {
            hex("415050").copyInto(this, 1)
            this[34] = 0x02
            hex("051c").copyInto(this, 41)
        }
    }
}
