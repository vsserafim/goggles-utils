package br.eti.serafim.gogglesutils.liveview

import android.content.Context
import android.view.Surface
import java.io.File
import java.io.IOException

/**
 * A connection, from the cable to the screen and to the recording, on a thread of its own.
 * The screen may come and go during it. Everything public is for the main thread.
 */
class ViewerSession(
    private val context: Context,
    private val source: VideoSource,
    private val log: (String) -> Unit,
    private val listener: Listener,
) {
    /** Called on the session's threads. */
    interface Listener {
        fun onSize(width: Int, height: Int)
        /** A file was closed; the recording may go on in another. */
        fun onRecorded(result: Recording.Result)
        /** @param failure null when the session ended because it was asked to. */
        fun onEnded(failure: Exception?)
    }

    private val began = System.nanoTime()
    @Volatile private var answered: Long? = null
    /** Also when it comes back after missing for long. */
    @Volatile private var firstVideo: Long? = null
    @Volatile private var lastVideo: Long? = null
    private var lastImage: Long? = null
    @Volatile private var stopped = false

    private val openingFile = File(context.filesDir, "abertura.h264")
    // The goggles may be in the middle of their stream, and then what they began with the
    // last time serves, as long as the parameters are the same.
    private val opening = StreamOpening(try { AccessUnit.parse(openingFile.readBytes()) } catch (_: IOException) { null })
    private val preroll = Preroll(opening)
    private val pictures = AccessUnitSplitter()
    private var openingSaved = false

    @Volatile private var player: H264Player? = null

    private val recordingLock = Any()
    private var recording: Recording? = null
    private var recordedParameters: Pair<ByteArray?, ByteArray?>? = null

    /** The user wants what arrives in a file; it stays on when a file has to end and another begin. */
    @Volatile var wantsRecording = false
        private set

    /** When the recording began, by System.nanoTime, or null while there is no file. */
    @Volatile var recordingSince: Long? = null
        private set

    /** The goggles answered, even if no video came. */
    val wasAnswered get() = answered != null

    val imagesPerSecond get() = player?.imagesPerSecond ?: 0

    init { Thread(::run, "session").start() }

    fun stage(): ViewerStage {
        player?.lastImage?.let { lastImage = it }
        return ViewerStage.of(System.nanoTime(), began, answered, firstVideo, lastVideo, lastImage)
    }

    /** Seconds since the last image, or 0. */
    fun imageAge(): Long = lastImage?.let { (System.nanoTime() - it) / 1_000_000_000 } ?: 0

    fun showOn(surface: Surface) {
        if (stopped) return
        player?.close()
        player = H264Player(surface, StreamOpening(opening.kept), log, listener::onSize)
    }

    /** Returns once the surface is no longer used. */
    fun leaveSurface() {
        player?.close()
        player = null
    }

    fun startRecording() { wantsRecording = true }

    fun stopRecording() {
        wantsRecording = false
        finishRecording()
    }

    /** Asks the session to end; onEnded tells when it did. */
    fun stop() { stopped = true }

    private fun run() {
        var why: Exception? = null
        try {
            source.receive(log, { if (answered == null) answered = System.nanoTime() }, ::receive) { stopped }
            log("Session ended.")
        } catch (failure: IOException) {
            why = failure.takeUnless { stopped }
            log("Session ended: ${failure.message}")
        } catch (failure: RuntimeException) {
            // A defect of the app, which on a phone without adb only the log can show.
            why = failure
            log("Unexpected error: ${failure.stackTraceToString()}")
        }
        stopped = true
        finishRecording()
        player?.close()
        listener.onEnded(why)
    }

    private fun receive(chunk: ByteArray) {
        val now = System.nanoTime()
        if (lastVideo.let { it == null || now - it > ViewerStage.PATIENCE_NS }) firstVideo = now
        lastVideo = now
        for (picture in pictures.append(chunk)) {
            val arrived = TimedPicture(picture, now / 1000)
            opening.observe(picture)
            preroll.observe(arrived)
            if (!openingSaved && picture.has(AccessUnit.IDR_SLICE)) opening.kept?.let { openingSaved = true; save(it) }
            player?.offer(picture, arrived.timeUs)
            record(arrived)
        }
    }

    private fun save(beginning: AccessUnit) = try {
        openingFile.writeBytes(beginning.bytes)
    } catch (failure: IOException) {
        log("The beginning of the video was not kept: $failure")
    }

    private fun record(arrived: TimedPicture) = synchronized(recordingLock) {
        val current = recording
        if (current?.ended == true) {
            // No space, or a failure: insisting would only repeat it.
            wantsRecording = false
            finishRecording()
        } else if (wantsRecording) {
            val parameters = opening.sps to opening.pps
            val fits = current != null && current.bytes < Recording.MAX_FILE && parameters == recordedParameters
            if (fits) current.offer(arrived)
            else preroll.begin()?.let { beginning ->
                // The new file begins with this picture, which the one before does not get.
                current?.finish(goesOn = true)
                recording = Recording(context, beginning, parameters.first!!, parameters.second!!, preroll.picturesPerSecond, log, listener::onRecorded)
                recordedParameters = parameters
                if (recordingSince == null) recordingSince = System.nanoTime()
            }
        }
    }

    private fun finishRecording() = synchronized(recordingLock) {
        recording?.finish()
        recording = null
        recordingSince = null
    }
}
