package br.eti.serafim.gogglesutils.liveview

import android.annotation.SuppressLint
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.SurfaceView
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.view.accessibility.AccessibilityManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.ScrollView
import android.widget.TextView
import br.eti.serafim.gogglesutils.Cor
import br.eti.serafim.gogglesutils.LadoALado
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.abaixo
import br.eti.serafim.gogglesutils.botao
import br.eti.serafim.gogglesutils.coluna
import br.eti.serafim.gogglesutils.dp
import br.eti.serafim.gogglesutils.passo
import br.eti.serafim.gogglesutils.pilula
import br.eti.serafim.gogglesutils.texto
import kotlin.math.ceil

/**
 * The one screen: the video on all of it, and over it either the controls, which go away
 * by themselves, or a panel that says what is missing for the video to come. It only
 * shows what it is told; ViewerActivity decides.
 */
@SuppressLint("ViewConstructor")
class ViewerScreen(context: Context, private val actions: Actions) : FrameLayout(context) {
    interface Actions {
        fun onRecord()
        fun onShareDiagnostics()
    }

    /** What the panel says. @property working the app is trying by itself, and needs no tap. */
    class Notice(
        val title: String, val text: String? = null, val steps: List<String> = emptyList(),
        val working: String? = null, val button: String? = null, val onButton: (() -> Unit)? = null,
    )

    val video = SurfaceView(context)
    private val frame = VideoFrame(context).apply { addView(video) }

    private val panelTitle = text(26f, bold = true)
    private val panelText = text(17f)
    private val panelSteps = column()
    private val panelWorking = text(17f)
    private val panelProgress = LinearLayout(context).apply {
        gravity = Gravity.CENTER_VERTICAL
        addView(ProgressBar(context).apply { indeterminateTintList = ColorStateList.valueOf(ACCENT) }, LinearLayout.LayoutParams(dp(28), dp(28)))
        addView(panelWorking, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { marginStart = dp(12) })
    }
    private val panelButton = button(17f, ACCENT, Color.BLACK)
    private val panelShare = button(15f, Color.TRANSPARENT, Color.WHITE, outlined = true).apply {
        setText(R.string.share)
        setOnClickListener { actions.onShareDiagnostics() }
    }
    private val panel = ScrollView(context).apply {
        setBackgroundColor(PANEL)
        isFillViewport = true
        addView(FrameLayout(context).apply {
            addView(column().apply {
                setPadding(dp(32), dp(20), dp(32), dp(20))
                addView(panelTitle)
                addView(panelText, spaced(8))
                addView(panelSteps, spaced(4))
                addView(panelProgress, spaced(16))
                addView(LadoALado(context, panelButton, panelShare, acima = 12, esticar = false), spaced(16))
            }, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.CENTER))
        })
    }

    private val status = text(15f).apply { background = pill(SCRIM); setPadding(dp(14), dp(8), dp(14), dp(8)) }
    private val share = button(15f, SCRIM, Color.WHITE).apply {
        setText(R.string.share)
        setOnClickListener { actions.onShareDiagnostics() }
    }
    private val recordMark = RecordMark(context)
    private val recordLabel = text(15f, bold = true).apply {
        gravity = Gravity.CENTER
        background = pill(SCRIM)
        setPadding(dp(12), dp(4), dp(12), dp(4))
        // The same width for both of its texts, whatever the language, so that the mark does not move.
        val widest = listOf(R.string.record, R.string.stop).maxOf { paint.measureText(context.getString(it)) }
        minWidth = maxOf(dp(88), ceil(widest).toInt() + paddingLeft + paddingRight)
    }
    private val record = column().apply {
        gravity = Gravity.CENTER_HORIZONTAL
        addView(recordMark, LinearLayout.LayoutParams(dp(80), dp(80)))
        addView(recordLabel, spaced(8).apply { width = WRAP_CONTENT })
        isClickable = true
        isFocusable = true
        setOnClickListener { actions.onRecord() }
        accessibilityDelegate = object : AccessibilityDelegate() {
            override fun onInitializeAccessibilityNodeInfo(host: View, info: android.view.accessibility.AccessibilityNodeInfo) {
                super.onInitializeAccessibilityNodeInfo(host, info)
                info.className = android.widget.Button::class.java.name
            }
        }
    }
    private val controls = FrameLayout(context).apply {
        addView(status, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.TOP or Gravity.CENTER_HORIZONTAL))
        addView(share, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.TOP or Gravity.END))
        addView(record, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.CENTER_VERTICAL or Gravity.END))
    }

    // In the corner, where most phones have a black bar beside the video: in the middle it
    // would hide what the goggles write over the image.
    private val recording = text(17f, bold = true).apply { background = pill(RECORDING); setPadding(dp(10), dp(4), dp(12), dp(4)) }
    private val frozen = text(17f, bold = true).apply {
        setTextColor(Color.BLACK)
        background = pill(WARNING)
        setPadding(dp(16), dp(6), dp(16), dp(6))
        accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE
    }

    private val messageText = text(16f)
    private val messageButton = button(16f, Color.TRANSPARENT, ACCENT)
    private val message = LinearLayout(context).apply {
        gravity = Gravity.CENTER_VERTICAL
        background = GradientDrawable().apply { setColor(MESSAGE); cornerRadius = dp(12).toFloat() }
        setPadding(dp(20), dp(4), dp(8), dp(4))
        accessibilityLiveRegion = ACCESSIBILITY_LIVE_REGION_POLITE
        addView(messageText, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { topMargin = dp(12); bottomMargin = dp(12); marginEnd = dp(12) })
        addView(messageButton)
    }

    private val overlay = FrameLayout(context).apply {
        addView(controls, LayoutParams(MATCH_PARENT, MATCH_PARENT))
        addView(frozen, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.TOP or Gravity.CENTER_HORIZONTAL))
    }
    private val corner = FrameLayout(context).apply {
        setPadding(dp(14), dp(14), dp(14), dp(14))
        addView(recording, LayoutParams(WRAP_CONTENT, WRAP_CONTENT, Gravity.TOP or Gravity.START))
    }
    private val messages = FrameLayout(context).apply {
        addView(message, LayoutParams(MATCH_PARENT, WRAP_CONTENT, Gravity.BOTTOM))
    }

    private var shown: Notice? = null
    private val hideControls = Runnable { controls.visibility = INVISIBLE }
    private val hideMessage = Runnable { message.visibility = GONE; raisePanel() }
    private var side = 0
    private var upright = false

    init {
        setBackgroundColor(Color.BLACK)
        listOf(frame, overlay, panel, corner, messages).forEach { addView(it, LayoutParams(MATCH_PARENT, MATCH_PARENT)) }
        listOf(controls, recording, frozen, message).forEach { it.visibility = GONE }
        setOnClickListener { if (shown == null) if (controls.visibility == VISIBLE) hideControls.run() else showControls() }
        setOnApplyWindowInsetsListener { _, insets -> keepClear(insets); insets }
        message.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> post(::raisePanel) }
    }

    /** The video uses the whole screen; what is over it stays off the camera and the rounded corners. */
    @Suppress("DEPRECATION")
    private fun keepClear(insets: WindowInsets) {
        val cutout = insets.displayCutout
        side = maxOf(cutout?.safeInsetLeft ?: 0, cutout?.safeInsetRight ?: 0, dp(20))
        val top = maxOf(cutout?.safeInsetTop ?: 0, dp(16))
        val bottom = maxOf(cutout?.safeInsetBottom ?: 0, dp(16))
        overlay.setPadding(side, top, side, bottom)
        messages.setPadding(messages.paddingLeft, top, messages.paddingRight, bottom)
        raisePanel()
    }

    /**
     * The message goes below what the panel says, and not over it. On a tablet, which has height to spare, the
     * lines of the panel are no longer than one reads well, and those of the message never are.
     */
    private fun raisePanel() {
        val beside = maxOf(side, (width - dp(MESSAGE_WIDTH)) / 2)
        if (messages.paddingLeft != beside) messages.setPadding(beside, messages.paddingTop, beside, messages.paddingBottom)
        val bottom = if (message.visibility == VISIBLE) messages.height - message.top else 0
        val sides = if (height < dp(TALL)) side else maxOf(side, (width - dp(READABLE)) / 2)
        if (panel.paddingLeft != sides || panel.paddingBottom != bottom) panel.setPadding(sides, 0, sides, bottom)
        record.translationY = if (upright && bottom > 0) -(bottom + dp(12) - overlay.paddingBottom).toFloat() else 0f
    }

    /** Android 16 lets a tablet stay upright: then the video leaves room below it, and the record button goes there. */
    override fun onSizeChanged(width: Int, height: Int, oldWidth: Int, oldHeight: Int) {
        super.onSizeChanged(width, height, oldWidth, oldHeight)
        if (upright != height > width) {
            upright = height > width
            record.layoutParams = LayoutParams(
                WRAP_CONTENT, WRAP_CONTENT,
                if (upright) Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL else Gravity.CENTER_VERTICAL or Gravity.END,
            )
        }
        post(::raisePanel)
    }

    fun setVideoSize(width: Int, height: Int) = frame.setRatio(width, height)

    /** Shows the panel with a notice, or the video alone when there is none. */
    fun notice(notice: Notice?) {
        if (notice == null) {
            if (shown != null || controls.visibility == GONE) showControls()
            shown = null
            panel.visibility = GONE
            return
        }
        panel.visibility = VISIBLE
        controls.visibility = GONE
        removeCallbacks(hideControls)
        val before = shown
        shown = notice
        if (before === notice) return
        panelTitle.text = notice.title
        panelText.show(notice.text)
        panelSteps.removeAllViews()
        notice.steps.forEachIndexed { i, step ->
            panelSteps.addView(context.passo(i + 1, step), spaced(10))
        }
        panelProgress.visibility = if (notice.working == null) GONE else VISIBLE
        panelWorking.text = notice.working
        panelButton.show(notice.button)
        panelButton.setOnClickListener { notice.onButton?.invoke() }
        panel.scrollTo(0, 0)
    }

    /** How the video is, for who asks with a tap; null when there is nothing good to say. */
    fun status(text: String?) { if (status.text.toString() != text.orEmpty()) status.show(text) }

    /** The time of the recording, or null when there is none. @param wanted the button stops it. */
    fun recording(text: String?, wanted: Boolean) {
        if (recording.text.toString() != text.orEmpty()) recording.show(text)
        if (recordMark.recording == wanted && recordLabel.text.isNotEmpty()) return
        recordMark.recording = wanted
        recordLabel.setText(if (wanted) R.string.stop else R.string.record)
        record.contentDescription = context.getString(if (wanted) R.string.stop_recording else R.string.record)
    }

    fun frozen(text: String?) { if (frozen.text.toString() != text.orEmpty()) frozen.show(text) }

    /** A passing message; a tap on the button also takes it away. */
    fun message(text: String, button: String? = null, onButton: () -> Unit = {}) {
        messageText.text = text
        messageButton.show(button)
        messageButton.setOnClickListener { hideMessage.run(); onButton() }
        message.visibility = VISIBLE
        removeCallbacks(hideMessage)
        postDelayed(hideMessage, if (button == null) 7_000 else 10_000)
    }

    private fun showControls() {
        controls.visibility = VISIBLE
        removeCallbacks(hideControls)
        // Whoever explores the screen by touch would lose them halfway.
        val exploring = context.getSystemService(AccessibilityManager::class.java).isTouchExplorationEnabled
        if (!exploring) postDelayed(hideControls, 5_000)
    }

    private fun TextView.show(text: String?) {
        this.text = text
        visibility = if (text == null) GONE else VISIBLE
    }

    private fun dp(value: Int) = context.dp(value)

    private fun column() = context.coluna()

    private fun spaced(top: Int) = context.abaixo(top)

    private fun pill(color: Int) = context.pilula(color)

    private fun text(size: Float, bold: Boolean = false) = context.texto(size, bold)

    private fun button(size: Float, color: Int, textColor: Int, outlined: Boolean = false) = context.botao(size, color, textColor, outlined)

    /** The sign of camera apps: a red disc to record, a red square to stop. */
    private class RecordMark(context: Context) : View(context) {
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG)
        var recording = false
            set(value) { field = value; invalidate() }

        override fun onDraw(canvas: Canvas) {
            val middle = width / 2f
            paint.color = SCRIM
            canvas.drawCircle(middle, middle, middle, paint)
            paint.color = Color.WHITE
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = width * 0.06f
            canvas.drawCircle(middle, middle, middle - paint.strokeWidth, paint)
            paint.style = Paint.Style.FILL
            paint.color = RECORDING
            val half = width * if (recording) 0.19f else 0.33f
            val corner = if (recording) width * 0.05f else half
            canvas.drawRoundRect(middle - half, middle - half, middle + half, middle + half, corner, corner, paint)
        }
    }

    private companion object {
        val ACCENT = Cor.DESTAQUE
        val RECORDING = Color.rgb(0xd3, 0x2f, 0x2f)
        val WARNING = Cor.ATENCAO
        val SCRIM = Color.argb(170, 0, 0, 0)
        val PANEL = Cor.FUNDO
        val MESSAGE = Color.rgb(0x26, 0x32, 0x38)
        const val TALL = 600
        const val MESSAGE_WIDTH = 560
        const val READABLE = 720
    }
}

/** Gives its child the largest size that keeps the proportion of the video, centered. */
private class VideoFrame(context: Context) : FrameLayout(context) {
    private var ratio = 16f / 9

    fun setRatio(width: Int, height: Int) {
        ratio = width.toFloat() / height
        requestLayout()
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        val width = MeasureSpec.getSize(widthSpec)
        val height = MeasureSpec.getSize(heightSpec)
        setMeasuredDimension(width, height)
        val fitted = minOf(width, (height * ratio).toInt())
        getChildAt(0).measure(
            MeasureSpec.makeMeasureSpec(fitted, MeasureSpec.EXACTLY),
            MeasureSpec.makeMeasureSpec((fitted / ratio).toInt(), MeasureSpec.EXACTLY),
        )
    }

    override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
        val child = getChildAt(0)
        val x = (right - left - child.measuredWidth) / 2
        val y = (bottom - top - child.measuredHeight) / 2
        child.layout(x, y, x + child.measuredWidth, y + child.measuredHeight)
    }
}
