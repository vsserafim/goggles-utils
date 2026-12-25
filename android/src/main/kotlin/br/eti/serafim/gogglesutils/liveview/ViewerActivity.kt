package br.eti.serafim.gogglesutils.liveview

import android.app.Activity
import android.app.PendingIntent
import android.content.ActivityNotFoundException
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.hardware.usb.UsbManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.SurfaceHolder
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.WindowManager
import br.eti.serafim.gogglesutils.Funcao
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.aplicativo
import br.eti.serafim.gogglesutils.cable.UsbCablePipe
import br.eti.serafim.gogglesutils.compartilharDiagnostico
import br.eti.serafim.gogglesutils.pcsim.TransmissionService

/**
 * Keeps a session going for as long as the goggles are on the cable and the app is on the
 * screen, and tells the screen what to show.
 */
open class ViewerActivity : Activity(), SurfaceHolder.Callback, ViewerSession.Listener, ViewerScreen.Actions {
    /** What there is at the other end of the cable. */
    protected enum class Cable { NOTHING, NOT_ALLOWED, READY }

    protected val log: (String) -> Unit = { aplicativo.log.line("LiveView: $it") }
    private val usb by lazy { getSystemService(UsbManager::class.java) }
    private val main = Handler(Looper.getMainLooper())
    private lateinit var screen: ViewerScreen

    private var visible = false
    private var session: ViewerSession? = null
    /** The last session failed with the goggles still on the cable, and another is coming. */
    private var failed = false
    /** The goggles as host are only tried when Android or the user says they are there: it
     *  keeps listing them long after they are gone. */
    private var accessoryWanted = false
    /** The session goes through them as host, where other settings matter. */
    private var asAccessory = false
    /** The other function has the cable, and only one uses it at a time. */
    private var waitingForCable = false
    /** Until when, by System.nanoTime, a recording that lost the connection goes on in another file. */
    private var resumeRecordingUntil: Long? = null

    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            when (intent.action) {
                PERMISSION -> look(mayAsk = false)
                // Android asks by itself which app should open them, and that gives the permission.
                UsbManager.ACTION_USB_DEVICE_ATTACHED -> { preferDevice(); look(mayAsk = false) }
                UsbManager.ACTION_USB_DEVICE_DETACHED, UsbManager.ACTION_USB_ACCESSORY_DETACHED ->
                    if (cable() == Cable.NOTHING) { session?.stop(); look() }
            }
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        screen = ViewerScreen(this, this)
        screen.video.holder.addCallback(this)
        setContentView(screen)
        useWholeScreen()
        val filter = IntentFilter(PERMISSION).apply {
            addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED)
            addAction(UsbManager.ACTION_USB_DEVICE_DETACHED)
            addAction(UsbManager.ACTION_USB_ACCESSORY_DETACHED)
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) registerReceiver(receiver, filter, RECEIVER_NOT_EXPORTED)
        else @Suppress("UnspecifiedRegisterReceiverFlag") registerReceiver(receiver, filter)
        noteAttached(intent)
        if (aplicativo.falhaPorContar()) screen.message(getString(R.string.last_failure), getString(R.string.share_short), ::onShareDiagnostics)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        noteAttached(intent)
        preferDevice()
        look()
    }

    private fun noteAttached(intent: Intent) {
        if (intent.action == UsbManager.ACTION_USB_ACCESSORY_ATTACHED) accessoryWanted = true
    }

    /** The goggles may begin as host and then change sides: nothing more comes the first way. */
    private fun preferDevice() {
        if (asAccessory && UsbCablePipe.achar(usb) != null) session?.stop()
    }

    override fun onStart() {
        super.onStart()
        Funcao.LIVEVIEW.lembrar(this)
        visible = true
        look()
        main.post(refresh)
    }

    override fun onStop() {
        visible = false
        main.removeCallbacksAndMessages(null)
        resumeRecordingUntil = null
        // The recording ends with the session, and is saved.
        session?.stop()
        super.onStop()
    }

    override fun onDestroy() {
        unregisterReceiver(receiver)
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) useWholeScreen()
    }

    // The goggles and the session

    /** Where the video comes from; the debug build has another activity with simulated goggles. */
    protected open fun source(): VideoSource {
        val device = UsbCablePipe.achar(usb)
        return VideoSource { log, onConnected, onVideo, stopped ->
            UsbCablePipe.descrever(usb, log)
            if (device != null) LiveSession(UsbCablePipe.abrir(usb, device, log), log, onVideo, onConnected).run(stopped)
            else AndroidAccessoryPipe.open(usb, log).use { AccessorySession(it, log, onVideo, onConnected).run(stopped) }
        }
    }

    protected open fun cable(): Cable {
        val device = UsbCablePipe.achar(usb)
        val accessory = if (device == null && accessoryWanted) AndroidAccessoryPipe.findGoggles(usb) else null
        return when {
            device == null && accessory == null -> Cable.NOTHING
            if (device != null) usb.hasPermission(device) else usb.hasPermission(accessory) -> Cable.READY
            else -> Cable.NOT_ALLOWED
        }
    }

    /** Begins a session if the goggles are there and there is none. */
    private fun look(mayAsk: Boolean = true) {
        if (!visible || session != null) return
        waitingForCable = TransmissionService.rodando
        if (waitingForCable) return show()
        when (cable()) {
            Cable.NOTHING -> failed = false
            Cable.NOT_ALLOWED -> if (mayAsk) askPermission()
            Cable.READY -> begin()
        }
        show()
    }

    private fun begin() {
        asAccessory = UsbCablePipe.achar(usb) == null && accessoryWanted
        val started = ViewerSession(applicationContext, source(), log, this)
        session = started
        screen.video.holder.surface.let { if (it.isValid) started.showOn(it) }
        if (resumeRecordingUntil.let { it != null && System.nanoTime() < it }) started.startRecording()
        resumeRecordingUntil = null
    }

    private fun askPermission() {
        // Mutable because the system adds its answer to it, and explicit, with the package.
        val flags = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) PendingIntent.FLAG_MUTABLE else 0
        val answer = PendingIntent.getBroadcast(this, 0, Intent(PERMISSION).setPackage(packageName), flags)
        val device = UsbCablePipe.achar(usb)
        if (device != null) usb.requestPermission(device, answer)
        else AndroidAccessoryPipe.findGoggles(usb)?.let { usb.requestPermission(it, answer) }
    }

    override fun onEnded(failed: Boolean) = runOnUiThread {
        val ended = session ?: return@runOnUiThread
        session = null
        if (visible && ended.wantsRecording) resumeRecordingUntil = System.nanoTime() + RESUME_NS
        accessoryWanted = false
        if (failed && asAccessory && UsbCablePipe.achar(usb) == null) screen.message(getString(R.string.accessory_failed))
        this.failed = failed && cable() != Cable.NOTHING
        // Right away could repeat the failure many times a second.
        if (this.failed) main.postDelayed({ look(mayAsk = false) }, RETRY_MS) else look(mayAsk = false)
        show()
    }

    override fun onSize(width: Int, height: Int) = runOnUiThread { screen.setVideoSize(width, height) }

    override fun surfaceCreated(holder: SurfaceHolder) { session?.showOn(holder.surface) }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) = Unit

    override fun surfaceDestroyed(holder: SurfaceHolder) { session?.leaveSurface() }

    // The screen

    private val refresh = object : Runnable {
        override fun run() {
            if (waitingForCable && !TransmissionService.rodando) look() else show()
            main.postDelayed(this, REFRESH_MS)
        }
    }

    private val busyNotice by lazy {
        ViewerScreen.Notice(getString(R.string.busy_title), getString(R.string.busy_text),
            button = getString(R.string.busy_button), onButton = { TransmissionService.parar(this) })
    }
    private val permissionNotice by lazy {
        ViewerScreen.Notice(getString(R.string.permission_title), getString(R.string.permission_text),
            button = getString(R.string.permission_button), onButton = { look() })
    }
    private val failedNotice by lazy {
        ViewerScreen.Notice(getString(R.string.failed_title), working = getString(R.string.failed_working),
            steps = texts(R.string.step_replug, R.string.step_close_fly, R.string.step_restart))
    }
    private val accessoryNotice by lazy {
        ViewerScreen.Notice(getString(R.string.no_video_title), working = getString(R.string.no_video_working),
            steps = texts(R.string.step_otg, R.string.step_replug))
    }
    private val waitingNotice by lazy { waiting(canConnect = false) }
    private val waitingOrConnectNotice by lazy { waiting(canConnect = true) }
    private val stageNotices by lazy {
        mapOf(
            ViewerStage.CONNECTING to ViewerScreen.Notice(getString(R.string.connecting_title), working = getString(R.string.connecting_working)),
            ViewerStage.NO_ANSWER to ViewerScreen.Notice(getString(R.string.no_answer_title), working = getString(R.string.no_answer_working),
                steps = texts(R.string.step_close_fly, R.string.step_replug, R.string.step_restart)),
            ViewerStage.NO_VIDEO to ViewerScreen.Notice(getString(R.string.no_video_title), working = getString(R.string.no_video_working),
                steps = texts(R.string.step_sharing_off, R.string.step_no_aircraft)),
            ViewerStage.NO_IMAGE to ViewerScreen.Notice(getString(R.string.no_image_title), getString(R.string.no_image_text),
                working = getString(R.string.no_image_working)),
        )
    }

    private fun waiting(canConnect: Boolean) = ViewerScreen.Notice(
        getString(R.string.waiting_title), working = getString(R.string.waiting_working),
        // The cable first: without it, the goggles do not let OTG be turned on.
        steps = texts(R.string.step_cable, R.string.step_otg, R.string.step_sharing),
        button = if (canConnect) getString(R.string.connect) else null, onButton = { accessoryWanted = true; look() },
    )

    private fun texts(vararg ids: Int) = ids.map(::getString)

    private fun show() {
        val session = session
        val stage = session?.stage()
        if (stage == ViewerStage.SHOWING) failed = false
        screen.notice(
            when {
                // Not to say at each attempt that all is well, and then that it is not.
                stage == ViewerStage.CONNECTING && failed -> failedNotice
                asAccessory && (stage == ViewerStage.NO_ANSWER || stage == ViewerStage.NO_VIDEO) -> accessoryNotice
                stage != null -> stageNotices[stage]
                waitingForCable -> busyNotice
                failed -> failedNotice
                cable() == Cable.NOT_ALLOWED -> permissionNotice
                AndroidAccessoryPipe.findGoggles(usb) != null -> waitingOrConnectNotice
                else -> waitingNotice
            },
        )
        screen.frozen(
            if (stage != ViewerStage.FROZEN) null
            else session.imageAge().coerceAtLeast(1).toInt().let { resources.getQuantityString(R.plurals.frozen, it, it) },
        )
        screen.status(if (stage == ViewerStage.SHOWING) session.imagesPerSecond.let { if (it == 0) getString(R.string.live) else getString(R.string.status, it) } else null)
        val since = session?.recordingSince
        screen.recording(
            when {
                session == null || !session.wantsRecording -> null
                since == null -> getString(R.string.recording_waiting)
                else -> getString(R.string.recording_time, clock((System.nanoTime() - since) / 1_000_000_000))
            },
            wanted = session?.wantsRecording == true,
        )
        if (session != null) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
    }

    private fun clock(seconds: Long): String =
        if (seconds < 3600) "%d:%02d".format(seconds / 60, seconds % 60) else "%d:%02d:%02d".format(seconds / 3600, seconds / 60 % 60, seconds % 60)

    @Suppress("DEPRECATION")
    private fun useWholeScreen() {
        window.attributes = window.attributes.apply {
            // The sooner the screen refreshes, the sooner each image shows.
            preferredRefreshRate = windowManager.defaultDisplay.supportedModes.maxOf { it.refreshRate }
            layoutInDisplayCutoutMode = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
            else WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.run {
                hide(WindowInsets.Type.systemBars())
                systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else window.decorView.systemUiVisibility = View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY or View.SYSTEM_UI_FLAG_FULLSCREEN or
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION or View.SYSTEM_UI_FLAG_LAYOUT_STABLE or
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
    }

    // What the user asks for

    override fun onRecord() {
        val session = session ?: return
        if (session.wantsRecording) session.stopRecording() else session.startRecording()
        show()
    }

    override fun onRecorded(result: Recording.Result) = runOnUiThread {
        when (result) {
            is Recording.Result.Failed -> {
                session?.stopRecording()
                when (result.reason) {
                    Recording.Reason.NO_SPACE -> screen.message(getString(R.string.not_saved_no_space))
                    Recording.Reason.NOT_WRITTEN -> screen.message(getString(R.string.not_saved), getString(R.string.share_short), ::onShareDiagnostics)
                    Recording.Reason.UNREADABLE -> screen.message(getString(R.string.saved_unreadable), getString(R.string.share_short), ::onShareDiagnostics)
                }
            }
            is Recording.Result.Saved -> {
                if (result.cutShort != null) session?.stopRecording()
                val time = clock(result.seconds)
                val text = when {
                    result.cutShort == Recording.Reason.NO_SPACE -> getString(R.string.saved_no_space, time)
                    result.cutShort != null -> getString(R.string.saved_not_written, time)
                    result.goesOn -> getString(R.string.saved_goes_on)
                    resumeRecordingUntil != null -> getString(R.string.saved_connection_lost, time)
                    else -> getString(R.string.saved, time)
                }
                screen.message(
                    if (result.missing == 0) text else resources.getQuantityString(R.plurals.saved_missing, result.missing, text, result.missing),
                    getString(R.string.open_recording),
                ) { open(result.uri) }
            }
        }
    }

    private fun open(recording: Uri) = try {
        startActivity(Intent(Intent.ACTION_VIEW).setDataAndType(recording, "video/mp4").addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION))
    } catch (_: ActivityNotFoundException) {
        screen.message(getString(R.string.no_player))
    }

    override fun onShareDiagnostics() = compartilharDiagnostico { screen.message(getString(R.string.no_diagnostics)) }

    private companion object {
        const val PERMISSION = "br.eti.serafim.gogglesutils.USB_DO_LIVEVIEW"
        const val REFRESH_MS = 250L
        const val RETRY_MS = 2_000L
        const val RESUME_NS = 30_000_000_000L
    }
}
