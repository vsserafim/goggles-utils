package br.eti.serafim.gogglesutils.liveview

import android.content.ContentValues
import android.content.Context
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.media.MediaMuxer
import android.net.Uri
import android.os.Environment
import android.provider.MediaStore
import java.io.IOException
import java.nio.ByteBuffer
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

/**
 * One MP4 file in the phone's gallery, with the images of the goggles at the times they
 * arrived, from the moment it is created. All happens on a thread of its own, which the
 * video never waits for. The file only shows up in the gallery once it is complete.
 *
 * @param beginning what Preroll.begin gives, with the parameters and the pace of that stream.
 */
class Recording(
    private val context: Context,
    private val beginning: List<TimedPicture>,
    private val sps: ByteArray,
    private val pps: ByteArray,
    private val picturesPerSecond: Int,
    private val log: (String) -> Unit,
    private val onEnded: (Result) -> Unit,
) {
    sealed interface Result {
        /**
         * @property missing images the phone was too slow for.
         * @property cutShort why it ended by itself, if it did.
         * @property goesOn the recording goes on in another file.
         */
        class Saved(val uri: Uri, val seconds: Long, val missing: Int, val cutShort: Reason?, val goesOn: Boolean) : Result
        class Failed(val reason: Reason) : Result
    }

    enum class Reason {
        NO_SPACE,
        /** The storage or the encoder failed. */
        NOT_WRITTEN,
        /** Written to the end, and yet it does not open; the file stays. */
        UNREADABLE,
    }

    private val name = "Goggles-" + SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(Date()) + ".mp4"
    private val pictures = LinkedBlockingQueue(beginning)
    private val waitingBytes = AtomicInteger(beginning.sumOf { it.picture.bytes.size })
    /** Pictures that did not even fit in the queue, and images the encoder had no time for. */
    private val refused = AtomicInteger()
    private var skipped = 0
    private var cutShort: Reason? = null
    @Volatile private var goesOn = false
    @Volatile private var finishing = false

    /** What the file holds so far. */
    @Volatile var bytes = 0L
        private set

    /** Closed by itself, for lack of space or a failure. */
    @Volatile var ended = false
        private set

    init { Thread(::run, "recording").start() }

    /** Takes the next picture, on the receiving thread. Never waits. */
    fun offer(arrived: TimedPicture) {
        if (finishing || ended) return
        if (waitingBytes.addAndGet(arrived.picture.bytes.size) > MAX_WAITING) {
            waitingBytes.addAndGet(-arrived.picture.bytes.size)
            refused.incrementAndGet()
        } else pictures.add(arrived)
    }

    /** Ends the file with what already arrived; onEnded tells how it went. */
    fun finish(goesOn: Boolean = false) {
        this.goesOn = goesOn
        finishing = true
    }

    private fun run() {
        var uri: Uri? = null
        val result = try {
            if (freeSpace() < NEEDED_TO_START) Result.Failed(Reason.NO_SPACE)
            else {
                uri = create()
                val seconds = write(uri)
                publish(uri)
                if (opens(uri)) Result.Saved(uri, seconds, refused.get() + skipped, cutShort, goesOn) else Result.Failed(Reason.UNREADABLE)
            }
        } catch (failure: Exception) {
            log("The recording $name failed: $failure")
            uri?.let(::discard)
            Result.Failed(if (freeSpace() < NEEDED_TO_GO_ON) Reason.NO_SPACE else Reason.NOT_WRITTEN)
        }
        ended = true
        pictures.clear()
        if (result is Result.Saved) log("Recording $name saved: ${result.seconds} s, ${bytes shr 20} MB, ${result.missing} images not recorded${result.cutShort?.let { ", cut short by $it" } ?: ""}.")
        onEnded(result)
    }

    /** Writes until finish is called, and returns the duration in seconds. */
    private fun write(uri: Uri): Long {
        val file = context.contentResolver.openFileDescriptor(uri, "rw") ?: throw IOException("Android did not open the file.")
        return file.use {
            val muxer = MediaMuxer(it.fileDescriptor, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)
            try {
                val track = Track(muxer)
                try {
                    Recompressor(beginning, sps, pps, picturesPerSecond).use { images ->
                        log("Recording $name, $picturesPerSecond pictures/s, with ${images.description}.")
                        write(images, track)
                    }
                } catch (failure: Exception) {
                    if (track.images == 0) throw failure
                    // What is already in the file may still be saved.
                    log("The recording $name stopped: $failure")
                    cutShort = if (freeSpace() < NEEDED_TO_GO_ON) Reason.NO_SPACE else Reason.NOT_WRITTEN
                }
                muxer.stop()
                log("$name: ${track.images} images, ${track.whole} of them whole.")
                track.lengthUs / 1_000_000
            } finally {
                muxer.release()
            }
        }
    }

    private fun write(images: Recompressor, track: Track) {
        var next: TimedPicture? = null
        var over = false
        var checked = System.nanoTime()
        while (true) {
            // The flag first: what was in the queue when it was raised still goes in.
            val last = finishing
            if (next == null && !over) next = if (last) pictures.poll() else pictures.poll(5, TimeUnit.MILLISECONDS)
            val arrived = next
            if (arrived != null) {
                if (images.give(arrived)) { waitingBytes.addAndGet(-arrived.picture.bytes.size); next = null }
            } else if (last && !over) over = images.end()
            val done = images.step(pictures.size, track)
            skipped = images.skipped
            if (done) return
            val now = System.nanoTime()
            if (now - checked > SPACE_CHECK_NS) {
                checked = now
                if (freeSpace() < NEEDED_TO_GO_ON) { cutShort = Reason.NO_SPACE; finishing = true }
            }
        }
    }

    /** The video in the file, whose times begin at 0. */
    private inner class Track(private val muxer: MediaMuxer) : Recompressor.Output {
        private var track = -1
        private var first = 0L
        private val sample = MediaCodec.BufferInfo()
        var images = 0
            private set
        var whole = 0
            private set
        var lengthUs = 0L
            private set

        override fun onFormat(format: MediaFormat) {
            track = muxer.addTrack(format)
            muxer.start()
        }

        override fun onSample(data: ByteBuffer, info: MediaCodec.BufferInfo) {
            if (images == 0) first = info.presentationTimeUs
            sample.set(info.offset, info.size, info.presentationTimeUs - first, info.flags and MediaCodec.BUFFER_FLAG_KEY_FRAME)
            muxer.writeSampleData(track, data, sample)
            images++
            if (sample.flags != 0) whole++
            lengthUs = sample.presentationTimeUs
            bytes += info.size
        }
    }

    private fun create(): Uri = context.contentResolver.insert(
        MediaStore.Video.Media.getContentUri(MediaStore.VOLUME_EXTERNAL_PRIMARY),
        ContentValues().apply {
            put(MediaStore.Video.Media.DISPLAY_NAME, name)
            put(MediaStore.Video.Media.MIME_TYPE, "video/mp4")
            put(MediaStore.Video.Media.RELATIVE_PATH, "${Environment.DIRECTORY_MOVIES}/$FOLDER")
            put(MediaStore.Video.Media.IS_PENDING, 1)
        },
    ) ?: throw IOException("Android did not create the file.")

    private fun opens(uri: Uri): Boolean {
        val extractor = MediaExtractor()
        return try {
            extractor.setDataSource(context, uri, null)
            extractor.selectTrack(0)
            extractor.sampleSize > 0
        } catch (failure: Exception) {
            log("The recording $name does not open: $failure")
            false
        } finally {
            extractor.release()
        }
    }

    /** Shows the file in the gallery. */
    private fun publish(uri: Uri) {
        val shown = context.contentResolver.update(uri, ContentValues().apply { put(MediaStore.Video.Media.IS_PENDING, 0) }, null, null)
        if (shown != 1) throw IOException("Android did not put the video in the gallery.")
    }

    private fun discard(uri: Uri) = try { context.contentResolver.delete(uri, null, null) } catch (_: Exception) { 0 }

    private fun freeSpace() = Environment.getExternalStorageDirectory().usableSpace

    companion object {
        const val FOLDER = "Goggles Utils"

        /** MediaMuxer writes 32-bit positions, so a file ends, and another begins, before 4 GB. */
        const val MAX_FILE = 3_500L shl 20

        private const val MAX_WAITING = 48 shl 20
        private const val NEEDED_TO_START = 500L shl 20
        private const val NEEDED_TO_GO_ON = 200L shl 20
        private const val SPACE_CHECK_NS = 2_000_000_000L
    }
}
