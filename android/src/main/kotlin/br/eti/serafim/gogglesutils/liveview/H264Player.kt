package br.eti.serafim.gogglesutils.liveview

import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.view.Surface
import java.io.Closeable
import java.io.IOException
import java.util.Locale
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.TimeUnit

/**
 * Shows the pictures on a surface with Android's own decoders, as early as they allow. A
 * decoder that shows nothing gives way to the next one, which starts from the same
 * pictures; one that stops in the middle starts again.
 */
class H264Player(
    private val surface: Surface,
    private val opening: StreamOpening,
    private val log: (String) -> Unit,
    private val onSize: (width: Int, height: Int) -> Unit,
) : Closeable {
    private class Arrival(val picture: AccessUnit, val timeUs: Long)

    private enum class End { CLOSED, NO_IMAGE, STOPPED }

    private val arrivals = ArrayBlockingQueue<Arrival>(120)
    private val statistics = Statistics()
    /** What the next decoder starts with, oldest first. */
    private var beginning: List<Arrival> = emptyList()

    /** When the last image went to the screen, by System.nanoTime, or null before the first. */
    @Volatile var lastImage: Long? = null
        private set
    /** Images shown in the last whole second. */
    @Volatile var imagesPerSecond = 0
        private set

    @Volatile private var closed = false
    private val worker = Thread({
        try { play() } catch (failure: RuntimeException) { log("Unexpected error in the image: ${failure.stackTraceToString()}") }
    }, "decoder").apply { start() }

    /** Takes the next picture, on the receiving thread. Never waits. */
    fun offer(picture: AccessUnit, timeUs: Long) {
        if (!closed && !arrivals.offer(Arrival(picture, timeUs))) statistics.dropped()
    }

    /** Returns once the surface is no longer used. */
    override fun close() {
        closed = true
        worker.join()
    }

    private fun play() {
        var decoders = emptyList<MediaCodecInfo>()
        while (waitForBeginning()) {
            if (decoders.isEmpty()) decoders = H264Codecs.decoders().also { all -> log("H.264 decoders: ${all.joinToString { it.name }}.") }
            val decoder = decoders.firstOrNull { it.name !in H264Codecs.unfit } ?: decoders.first().also { H264Codecs.unfit.clear() }
            val shownBefore = lastImage
            val end = try {
                decode(decoder, patient = decoders.all { it.name in H264Codecs.unfit || it == decoder })
            } catch (failure: MediaCodec.CodecException) {
                log("${decoder.name} failed: ${failure.diagnosticInfo}"); null
            } catch (failure: IllegalStateException) {
                log("${decoder.name} failed: $failure"); null
            } catch (failure: IllegalArgumentException) {
                log("${decoder.name} refused the configuration: $failure"); null
            } catch (failure: IOException) {
                log("${decoder.name} did not open: $failure"); null
            }
            when {
                end == End.CLOSED -> return
                // It did work, so it gets another chance, with what comes from now on.
                lastImage != shownBefore -> beginning = emptyList()
                else -> { H264Codecs.unfit.add(decoder.name); if (end == null) Thread.sleep(200) }
            }
        }
    }

    /** Takes pictures until the stream can begin; false when the player closed. */
    private fun waitForBeginning(): Boolean {
        while (beginning.isEmpty()) {
            if (closed) return false
            val arrival = next(10) ?: continue
            beginning = opening.beginAt(arrival.picture)?.let { pictures ->
                // Decoders tell the pictures apart by their times.
                pictures.mapIndexed { i, picture -> Arrival(picture, arrival.timeUs - (pictures.size - 1 - i) * 1000) }
            } ?: continue
        }
        return !closed
    }

    private fun next(waitMs: Long): Arrival? = arrivals.poll(waitMs, TimeUnit.MILLISECONDS)?.also { opening.observe(it.picture) }

    private fun decode(decoder: MediaCodecInfo, patient: Boolean): End {
        val codec = MediaCodec.createByCodecName(decoder.name)
        try {
            codec.configure(format(decoder), surface, null, 0)
            codec.start()
            val started = System.nanoTime()
            val output = MediaCodec.BufferInfo()
            val waiting = ArrayDeque(beginning)
            // Kept for another decoder until this one shows something.
            val taken = ArrayList(beginning)
            var fed = 0
            var inside = 0
            var sinceImage = 0
            var last = started
            while (!closed) {
                // With a picture inside, what comes out of the decoder is worth more than waiting here.
                if (waiting.isEmpty()) next(if (inside > 0) 0 else 10)?.let {
                    waiting.add(it)
                    sinceImage++
                    if (last == started) taken.add(it)
                }
                if (waiting.isNotEmpty() && waiting.first().let { codec.give(it.picture, it.timeUs, 2_000, statistics::dropped) }) { waiting.removeFirst(); fed++; inside++ }
                var index = codec.dequeueOutputBuffer(output, if (inside > 0) 2_000 else 0)
                while (index != MediaCodec.INFO_TRY_AGAIN_LATER) {
                    if (index == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) resized(codec.outputFormat)
                    else if (index >= 0) {
                        // Late pictures only lead to the current one.
                        codec.releaseOutputBuffer(index, waiting.size + arrivals.size < 4)
                        if (inside > 0) inside--
                        if (last == started) {
                            log("First image from ${decoder.name}, %d ms and $fed pictures after it started.".format((System.nanoTime() - started) / 1_000_000))
                            taken.clear()
                            H264Codecs.proven = decoder.name
                            statistics.begin()
                        } else statistics.shown(System.nanoTime() / 1000 - output.presentationTimeUs)
                        last = System.nanoTime()
                        lastImage = last
                        sinceImage = 0
                    }
                    index = codec.dequeueOutputBuffer(output, 0)
                }
                val silence = System.nanoTime() - last
                // Not a matter of how many pictures went in: a decoder that waits for an IDR
                // may also stop taking input.
                if (last == started && !patient && silence > FIRST_IMAGE_NS) {
                    log("${decoder.name} took $fed pictures and showed no image.")
                    beginning = taken
                    return End.NO_IMAGE
                }
                if (last != started && silence > STOPPED_NS && sinceImage + arrivals.size > 20) {
                    log("${decoder.name} stopped showing the image.")
                    return End.STOPPED
                }
                imagesPerSecond = statistics.perSecond()
                statistics.report(log)
            }
            return End.CLOSED
        } finally {
            codec.release()
        }
    }

    private fun format(decoder: MediaCodecInfo): MediaFormat {
        val sps = opening.sps!!
        log("H.264 parameters: ${SequenceParameters.parse(sps) ?: "not read"}.")
        val format = H264Codecs.decoderFormat(sps, opening.pps!!)
        format.setInteger(MediaFormat.KEY_PRIORITY, 0) // real time
        // More than the goggles send, so that the hardware does not slow down to just keep up.
        format.setInteger(MediaFormat.KEY_OPERATING_RATE, 120)
        val lowLatency = H264Codecs.hasLowLatency(decoder)
        if (lowLatency) format.setInteger(MediaFormat.KEY_LOW_LATENCY, 1)
        log("Starting ${decoder.name}, ${if (lowLatency) "in" else "without a"} low-latency mode.")
        return format
    }

    private fun resized(format: MediaFormat) {
        var width = format.getInteger(MediaFormat.KEY_WIDTH)
        var height = format.getInteger(MediaFormat.KEY_HEIGHT)
        if (format.containsKey("crop-right") && format.containsKey("crop-left")) width = format.getInteger("crop-right") - format.getInteger("crop-left") + 1
        if (format.containsKey("crop-bottom") && format.containsKey("crop-top")) height = format.getInteger("crop-bottom") - format.getInteger("crop-top") + 1
        onSize(width, height)
    }

    /** Of the decoder thread, but for the dropped pictures. */
    private class Statistics {
        private var since = System.nanoTime()
        private var second = since
        private var inSecond = 0
        private var lastSecond = 0
        private var shown = 0
        private var delayUs = 0L
        private var longestDelayUs = 0L
        private var dropped = 0

        @Synchronized fun dropped() { dropped++ }

        fun shown(delay: Long) { inSecond++; shown++; delayUs += delay; longestDelayUs = maxOf(longestDelayUs, delay) }

        fun perSecond(): Int {
            val now = System.nanoTime()
            if (now - second >= 1_000_000_000) {
                lastSecond = Math.round(inSecond * 1e9 / (now - second)).toInt()
                second = now
                inSecond = 0
            }
            return lastSecond
        }

        fun begin() { second = System.nanoTime(); inSecond = 0; lastSecond = 0; restart() }

        fun restart() { since = System.nanoTime(); shown = 0; delayUs = 0; longestDelayUs = 0 }

        @Synchronized fun report(log: (String) -> Unit) {
            val seconds = (System.nanoTime() - since) / 1e9
            if (seconds < 10) return
            if (shown + dropped > 0) log("Video: %.0f pictures/s, %d lost in the app; from the cable to the screen, %.1f ms on average, %.1f at worst.".format(Locale.ROOT,
                shown / seconds, dropped, if (shown == 0) 0.0 else delayUs / 1000.0 / shown, longestDelayUs / 1000.0))
            dropped = 0
            restart()
        }
    }

    private companion object {
        const val FIRST_IMAGE_NS = 1_500_000_000L
        const val STOPPED_NS = 2_000_000_000L
    }
}
