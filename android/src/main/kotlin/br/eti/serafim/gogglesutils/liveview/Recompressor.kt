package br.eti.serafim.gogglesutils.liveview

import android.media.MediaCodec
import android.media.MediaFormat
import android.os.Bundle
import android.view.Surface
import java.io.Closeable
import java.nio.ByteBuffer

/**
 * Compresses the stream of the goggles again, with a whole picture every second. Theirs has
 * only the first one, and a file made of it opens, but its cover in the gallery is that
 * first picture, and players cannot jump to any other point.
 *
 * The images go from the decoder straight to the encoder, inside the phone's video hardware.
 * For one thread, which calls give and then step, over and over.
 *
 * @param beginning what Preroll.begin gives; only its last image goes to the encoder.
 */
class Recompressor(beginning: List<TimedPicture>, sps: ByteArray, pps: ByteArray, picturesPerSecond: Int) : Closeable {
    interface Output {
        /** Once, before the first sample. */
        fun onFormat(format: MediaFormat)
        fun onSample(data: ByteBuffer, info: MediaCodec.BufferInfo)
    }

    private val from = beginning.last().timeUs
    private val info = MediaCodec.BufferInfo()
    private lateinit var surface: Surface
    private val encoder: MediaCodec
    private val decoder: MediaCodec
    private var lastTimeUs = Long.MIN_VALUE
    private var ending = false
    private var sinceImage = 0
    private var inEncoder = 0
    /** The time of the last whole picture that came out, or was asked for. */
    private var wholeUs = 0L
    private var lastImage = System.nanoTime()

    /** Images the encoder did not get, for the phone was late or they did not fit. */
    var skipped = 0
        private set

    val description get() = "${decoder.name} and ${encoder.name}"

    init {
        val size = SequenceParameters.parse(sps) ?: throw IllegalStateException("H.264 parameters not read.")
        encoder = H264Codecs.startEncoder(size, picturesPerSecond) { surface = it.createInputSurface() }
        var opened: MediaCodec? = null
        try {
            opened = MediaCodec.createByCodecName(H264Codecs.recordingDecoder(beginning.first().picture.has(AccessUnit.IDR_SLICE)))
            opened.configure(H264Codecs.decoderFormat(sps, pps), surface, null, 0)
            opened.start()
            decoder = opened
        } catch (failure: Exception) {
            opened?.release()
            encoder.release()
            surface.release()
            throw failure
        }
    }

    /** Takes a picture, in order; false when there is no room for it yet. */
    fun give(arrived: TimedPicture): Boolean {
        // Those that came together would otherwise have the same time, and the encoder takes only one of them.
        val time = maxOf(lastTimeUs + SHORTEST_US, arrived.timeUs)
        if (!decoder.give(arrived.picture, time, WAIT_US) { skipped++ }) return false
        lastTimeUs = time
        sinceImage++
        return true
    }

    /** No more pictures; false when it has to be told again. */
    fun end(): Boolean {
        val index = decoder.dequeueInputBuffer(WAIT_US)
        if (index < 0) return false
        decoder.queueInputBuffer(index, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
        ending = true
        return true
    }

    /**
     * Hands over what is ready. An encoder slower than the stream gets fewer images.
     *
     * @param waiting pictures not given yet.
     * @return true after the last sample.
     */
    fun step(waiting: Int, output: Output): Boolean {
        while (true) {
            val index = decoder.dequeueOutputBuffer(info, 0)
            if (index == MediaCodec.INFO_TRY_AGAIN_LATER) break
            if (index < 0) continue
            alive()
            val last = info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0
            val wanted = (info.size > 0 || !last) && info.presentationTimeUs >= from
            // Behind, the encoder sets the pace, and the images it misses are spread over time.
            val late = waiting >= LATE && inEncoder >= BUSY
            if (wanted) if (late) skipped++ else inEncoder++
            decoder.releaseOutputBuffer(index, wanted && !late)
            if (last) encoder.signalEndOfInputStream()
        }
        while (true) {
            val index = encoder.dequeueOutputBuffer(info, 0)
            if (index == MediaCodec.INFO_TRY_AGAIN_LATER) break
            if (index == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED) output.onFormat(encoder.outputFormat)
            if (index < 0) continue
            alive()
            // The parameters already went in the format.
            if (info.size > 0 && info.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG == 0) {
                inEncoder--
                askForWhole()
                output.onSample(encoder.getOutputBuffer(index)!!, info)
            }
            encoder.releaseOutputBuffer(index, false)
            if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) return true
        }
        if ((ending || sinceImage + waiting > MISSED) && System.nanoTime() - lastImage > STOPPED_NS) {
            throw IllegalStateException("$description stopped responding.")
        }
        return false
    }

    /** The encoder counts pictures, and at a pace below the expected one they would take more than a second. */
    private fun askForWhole() {
        if (info.flags and MediaCodec.BUFFER_FLAG_KEY_FRAME != 0) wholeUs = info.presentationTimeUs
        else if (info.presentationTimeUs - wholeUs >= LONGEST_US) {
            wholeUs = info.presentationTimeUs
            encoder.setParameters(Bundle().apply { putInt(MediaCodec.PARAMETER_KEY_REQUEST_SYNC_FRAME, 0) })
        }
    }

    private fun alive() {
        sinceImage = 0
        lastImage = System.nanoTime()
    }

    override fun close() {
        decoder.release()
        encoder.release()
        surface.release()
    }

    private companion object {
        const val WAIT_US = 2_000L
        const val SHORTEST_US = 1_000L
        const val LONGEST_US = 1_100_000L
        const val LATE = 100
        const val BUSY = 4
        const val MISSED = 50
        const val STOPPED_NS = 5_000_000_000L
    }
}
