package br.eti.serafim.gogglesutils.pcsim

import android.Manifest
import android.accessibilityservice.AccessibilityService
import android.accessibilityservice.GestureDescription
import android.accessibilityservice.GestureDescription.StrokeDescription
import android.annotation.TargetApi
import android.content.ComponentName
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Color
import android.graphics.Path
import android.graphics.PixelFormat
import android.graphics.Rect
import android.graphics.Region
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.provider.Settings
import android.view.Gravity
import android.view.MotionEvent
import android.view.WindowManager
import android.view.accessibility.AccessibilityEvent
import android.widget.TextView
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.dp
import kotlin.math.abs

/**
 * The device screen black, and the touches on it moving a cursor that only the goggles show. In the capture of a
 * single app, Android leaves the black window out. In the capture of the whole screen, the window goes along: then it
 * lets through a little of the light from below, with the screen brightness at the minimum, and [FramePainter]
 * multiplies it back, by [ganho]. To know which of the two the user chose, the window first shows up in an almost
 * black color, the [ASSINATURA], which only reaches the frame with the whole screen.
 *
 * The cursor taps on the mirror that goes to the goggles, and not on the device screen: Android takes the tap from
 * the mirror to the app, underneath the black window. On the screen itself, the real fingers would cancel the fake
 * ones. With the whole screen, the mirror has the black window too, and it leaves a touch hole under the cursor.
 *
 * The screen only goes dark with the video already in the goggles. If the video drops, the screen stays black, with a
 * notice: people around must not get to see the app because the cable came loose. The screen comes back with the
 * three fingers, with the end of the transmission or with the captured app out of the front.
 *
 * The service only stays on in Android during the transmission: with it on, some banking apps do not open.
 */
@TargetApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
class Touchpad : AccessibilityService() {
    private lateinit var janelas: WindowManager
    private var preta: TextView? = null

    /** The resource of what is written on the black screen, or 0, with nothing. */
    private var escrito = 0
    private var dedos = FingerTracker(1f)
    private var encaixe = Encaixe(1, 1)
    private var daBorda = false
    private val rolagem = Rolagem()

    override fun onServiceConnected() {
        // Nobody asked for it: Android turns it back on, for example, after the app crashes.
        if (!querido && podeLigar(this)) return disableSelf()
        janelas = getSystemService(WindowManager::class.java)
        atual = this
        acertar()
    }

    override fun onAccessibilityEvent(event: AccessibilityEvent?) = Unit
    override fun onInterrupt() = Unit

    override fun onDestroy() {
        if (atual === this) {
            atual = null
            esconder()
        }
        super.onDestroy()
    }

    private fun mostrar() {
        if (preta != null) return
        dedos = FingerTracker(resources.displayMetrics.density)
        medir()
        cursor = encaixe.centro
        ocioso = true
        val v = TextView(this).apply {
            setBackgroundColor(ASSINATURA)
            setTextColor(Color.GRAY)
            textSize = 16f
            gravity = Gravity.CENTER
            setPadding(dp(24), 0, dp(24), 0)
            setOnTouchListener { _, e -> tocaram(e); true }
            // Without Android's back gesture at the edges, as far as it lets a window ask for that.
            addOnLayoutChangeListener { _, e, t, d, b, _, _, _, _ -> systemGestureExclusionRects = listOf(Rect(0, 0, d - e, b - t)) }
        }
        val p = WindowManager.LayoutParams(
            WindowManager.LayoutParams.TYPE_ACCESSIBILITY_OVERLAY,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN or
                WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
            PixelFormat.OPAQUE,
        )
        p.screenBrightness = WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_OFF
        p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        janelas.addView(v, p)
        preta = v
        escrito = 0
        if (telaInteira) return desvendar()
        pintados = 0
        desdeMs = SystemClock.uptimeMillis()
        procurando = true
    }

    /**
     * It is now known whether the window goes to the goggles: it turns black and teaches the gestures, and the
     * touchpad begins.
     */
    private fun comecarAUsar() {
        val v = preta ?: return
        v.setBackgroundColor(Color.BLACK)
        avisar(AJUDA)
        if (telaInteira) {
            v.postDelayed({ if (preta === v) desvendar() }, AJUDA_NOS_OCULOS_MS)
            return
        }
        usar(false)
        v.postDelayed({ if (preta === v && escrito == AJUDA) avisar(0) }, AJUDA_MS)
        janelas.updateViewLayout(v, (v.layoutParams as WindowManager.LayoutParams).apply {
            screenBrightness = WindowManager.LayoutParams.BRIGHTNESS_OVERRIDE_NONE
        })
    }

    /** With the whole screen, lets the capture see, very dark, what is underneath, for [FramePainter] to brighten. */
    private fun desvendar() {
        val v = preta ?: return
        v.setBackgroundColor(Color.BLACK)
        if (escrito == AJUDA) avisar(0)
        trocarGanho(GANHO)
        janelas.updateViewLayout(v, (v.layoutParams as WindowManager.LayoutParams).apply { alpha = 1 - 1 / GANHO })
        usar(false)
    }

    /**
     * With the whole screen, lets through the touch that falls under the cursor. The hole only exists with a finger
     * already on the screen, and for a moment more, so that the first one, which may land there, does not end up in
     * the app.
     */
    private fun furar() {
        val v = preta ?: return
        val c = encaixe.naTela(cursor ?: return)
        val b = janelas.maximumWindowMetrics.bounds
        val r = Region(0, 0, b.width(), b.height())
        r.op(c.x.toInt() - FURO, c.y.toInt() - FURO, c.x.toInt() + FURO, c.y.toInt() + FURO, Region.Op.DIFFERENCE)
        v.rootSurfaceControl?.setTouchableRegion(r)
    }

    private val tapar = Runnable { preta?.rootSurfaceControl?.setTouchableRegion(null) }

    /** Shows the cursor and, with no finger on the screen, counts the time until it goes away. */
    private fun usar(comDedo: Boolean) {
        ocioso = false
        principal.removeCallbacks(ficouOcioso)
        if (!comDedo) principal.postDelayed(ficouOcioso, CURSOR_SOME_MS)
    }

    private fun avisar(texto: Int) {
        escrito = texto
        preta?.text = if (texto == 0) "" else getString(texto)
    }

    private fun esconder() {
        cursor = null
        procurando = false
        if (ganhoDeAgora != 1f) trocarGanho(1f)
        preta?.let(janelas::removeViewImmediate)
        preta = null
    }

    private fun medir() {
        val b = janelas.maximumWindowMetrics.bounds
        encaixe = Encaixe(b.width(), b.height())
    }

    private fun tocaram(e: MotionEvent) {
        val saindo = if (e.actionMasked == MotionEvent.ACTION_POINTER_UP) e.actionIndex else -1
        val ficam = (0 until e.pointerCount).filter { it != saindo }
        val tomado = e.actionMasked == MotionEvent.ACTION_CANCEL
        val acabou = e.actionMasked == MotionEvent.ACTION_UP || tomado
        if (e.actionMasked == MotionEvent.ACTION_DOWN) {
            medir() // the screen may have rotated
            principal.removeCallbacks(tapar)
            if (telaInteira) furar()
            daBorda = e.y > preta!!.height - BORDA_DP * resources.displayMetrics.density
        }
        if (acabou && telaInteira) principal.postDelayed(tapar, FURO_MS)
        usar(comDedo = !acabou)
        // The gesture to go home is Android's, which takes it from this window and does not always tell the capture.
        // With a single app, that app has already left the front, and the screen comes back, for the user to open it
        // again.
        if (tomado && daBorda && !telaInteira) return querer(false)
        val g = if (tomado) dedos.perdeu() else dedos.mudou(
            if (acabou) 0 else ficam.size, ficam.map(e::getX).average().toFloat(), ficam.map(e::getY).average().toFloat(), e.eventTime,
        )
        if (g != null) fazer(g)
    }

    private fun fazer(g: Gesto) {
        val onde = cursor ?: return
        when (g) {
            is Gesto.Mover -> {
                cursor = encaixe.andar(onde, g.dx, g.dy)
                if (telaInteira) furar()
            }
            is Gesto.Rolar -> rolagem.andar(g.dx, g.dy)
            Gesto.FimDaRolagem -> rolagem.acabar()
            Gesto.Toque -> fazerTraco(StrokeDescription(reta(onde, onde), 0, TOQUE_MS), null)
            Gesto.ToqueLongo -> fazerTraco(StrokeDescription(reta(onde, onde), 0, APERTO_MS), null)
            Gesto.Voltar -> performGlobalAction(GLOBAL_ACTION_BACK)
            Gesto.Sair -> querer(false)
        }
    }

    private fun reta(de: Lugar, a: Lugar) = Path().apply { moveTo(de.x, de.y); lineTo(a.x, a.y) }

    private fun fazerTraco(t: StrokeDescription, aoFim: GestureResultCallback?) =
        espelho >= 0 && dispatchGesture(GestureDescription.Builder().setDisplayId(espelho).addStroke(t).build(), aoFim, null)

    /** A fake finger that drags from the cursor while the two real ones move. */
    private inner class Rolagem : GestureResultCallback() {
        private var traco: StrokeDescription? = null
        private var ponta = Lugar(0f, 0f)
        private var faltaX = 0f
        private var faltaY = 0f
        private var indo = false
        private var acabando = false

        fun andar(dx: Float, dy: Float) {
            faltaX += dx
            faltaY += dy
            acabando = false
            seguir()
        }

        fun acabar() {
            acabando = true
            seguir()
        }

        /** Sends how much the fingers moved since the last stroke; Android accepts one at a time. */
        private fun seguir() {
            if (indo) return
            val antes = traco
            val parado = faltaX == 0f && faltaY == 0f
            if (parado && (antes == null || !acabando)) return
            if (antes == null) ponta = cursor ?: return zerar()
            val ate = encaixe.andar(ponta, faltaX, faltaY)
            // At the edge, the fake finger leaves, and whatever comes next starts again at the cursor.
            val naBorda = !parado && ate == encaixe.andar(ate, faltaX, faltaY)
            val continua = !acabando && !naBorda
            val caminho = reta(ponta, ate)
            faltaX = 0f
            faltaY = 0f
            ponta = ate
            val novo = antes?.continueStroke(caminho, 0, PASSO_MS, continua) ?: StrokeDescription(caminho, 0, PASSO_MS, continua)
            traco = if (continua) novo else null
            indo = fazerTraco(novo, this)
            if (!indo) zerar()
        }

        private fun zerar() {
            traco = null
            faltaX = 0f
            faltaY = 0f
        }

        override fun onCompleted(g: GestureDescription?) {
            indo = false
            seguir()
        }

        override fun onCancelled(g: GestureDescription?) {
            indo = false
            zerar()
        }
    }

    companion object {
        private const val TOQUE_MS = 50L
        private const val APERTO_MS = 700L
        private const val PASSO_MS = 16L
        private const val BORDA_DP = 48
        private const val CURSOR_SOME_MS = 5000L
        private const val AJUDA_MS = 6000L
        private val AJUDA = R.string.touchpad_help
        private const val AJUDA_NOS_OCULOS_MS = 3000L
        private const val PROCURA_MS = 700L
        private const val PROCURA_QUADROS = 40
        private const val TROCA_MS = 300L

        /**
         * The white from below reaches the capture with [TONS], out of 255: fewer leave the phone blacker, and the
         * goggles with fewer colors. With 21, the phone gives 0.4% of the light it would, and with the brightness at
         * the minimum on top of that.
         */
        private const val TONS = 21
        private const val GANHO = 255f / TONS
        private const val FURO = 4
        private const val FURO_MS = 300L
        private val ASSINATURA = Color.rgb(2, 12, 2)
        private val NAO_LIGOU = UiText(R.string.touchpad_not_on, ingles = "Android did not turn on the touchpad")
        private val SEM_OCULOS = R.string.touchpad_no_goggles
        private const val ESPERA_SAIR_MS = 1500L
        private const val ESPERA_LIGAR_MS = 5000L

        private val principal = Handler(Looper.getMainLooper())
        @Volatile private var atual: Touchpad? = null
        private var transmitindo = false
        private var aVista = true
        private val saiuDaFrente = Runnable { aVista = false; acertar() }

        /** Whether Android has what the touchpad uses: the capture of a single app and tapping on a virtual display. */
        val existe = Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE

        /**
         * Whether the touchpad can be asked for. If not, the user still has to turn on the service in Android's
         * Accessibility.
         */
        fun permitido(c: Context) = atual != null || podeLigar(c)

        private fun podeLigar(c: Context) =
            c.checkSelfPermission(Manifest.permission.WRITE_SECURE_SETTINGS) == PackageManager.PERMISSION_GRANTED

        /** Whether the user asked for the touchpad in this transmission. */
        @Volatile var querido = false
            private set

        /**
         * The middle of the cursor, or null, without the touchpad. When idle, it stays in place, and a tap still
         * clicks there.
         */
        @Volatile private var cursor: Lugar? = null
        @Volatile private var ocioso = false
        private val ficouOcioso = Runnable { ocioso = true }

        /** Where the goggles show the cursor, or null if they do not show it. */
        val cursorNosOculos: Lugar? get() = if (ocioso) null else cursor

        /** The number of the virtual display that goes to the goggles, or -1 if the touchpad cannot tap on it. */
        @Volatile var espelho = -1

        @Volatile private var ganhoDeAgora = 1f
        @Volatile private var trocaAteMs = 0L

        /**
         * What to multiply the light of the capture by. During the switch, zero: brightening the screen without the
         * window would give a flash.
         */
        val ganho: Float get() = if (SystemClock.uptimeMillis() < trocaAteMs) 0f else ganhoDeAgora

        private fun trocarGanho(novo: Float) {
            trocaAteMs = SystemClock.uptimeMillis() + TROCA_MS
            ganhoDeAgora = novo
        }

        /** Whether the capture was already seen to be of the whole screen. It holds until the transmission ends. */
        private var telaInteira = false

        /** Whether it is still to be known if the black window reaches the goggles. */
        @Volatile var procurando = false
            private set
        @Volatile private var pintados = 0
        @Volatile private var desdeMs = 0L

        /** The color of a frame at one point, to look for the [ASSINATURA] in it. */
        fun viu(rgb: Int) {
            fun perto(de: Int) = abs((rgb shr de and 255) - (ASSINATURA shr de and 255)) <= 2
            pintados++
            when {
                perto(16) && perto(8) && perto(0) -> principal.post { descobrir(true) }
                // Time alone is not enough: with the goggles stalling, the frames stop.
                pintados >= PROCURA_QUADROS && SystemClock.uptimeMillis() - desdeMs >= PROCURA_MS -> principal.post { descobrir(false) }
            }
        }

        private fun descobrir(inteira: Boolean) {
            if (!procurando) return
            procurando = false
            telaInteira = inteira
            PcSimLog.anotar(if (inteira) "touchpad on the whole screen" else "touchpad on a single app")
            // In the goggles, what is in front is in charge, and this app has already done its part.
            if (inteira && PcSimActivity.naFrente) atual?.performGlobalAction(GLOBAL_ACTION_HOME)
            atual?.comecarAUsar()
        }

        /** A new transmission: the capture may be another one. */
        fun comecar() {
            principal.post { telaInteira = false }
            aparecer(true)
        }

        private fun querer(sim: Boolean) {
            querido = sim
            principal.post(::acertar)
        }

        /**
         * The user wants the touchpad in this transmission. It shows up when the service is on and the video reaches
         * the goggles.
         */
        fun pedir(c: Context) {
            querer(true)
            if (atual != null) return
            if (podeLigar(c)) ligarNoAndroid(c)
            principal.postDelayed({ if (querido && atual == null) PcSimLog.avisar(NAO_LIGOU) }, ESPERA_LIGAR_MS)
        }

        private fun ligarNoAndroid(c: Context) {
            val chave = Settings.Secure.ENABLED_ACCESSIBILITY_SERVICES
            // The services of the other apps are in the same list, and stay in it.
            val ligados = Settings.Secure.getString(c.contentResolver, chave).orEmpty().split(':').filter(String::isNotEmpty)
            val este = ComponentName(c, Touchpad::class.java).flattenToShortString()
            Settings.Secure.putString(c.contentResolver, chave, (ligados + este).distinct().joinToString(":"))
        }

        /** At the end of the transmission, with or without the touchpad: turns the service off in Android. */
        fun acabar() {
            querido = false
            principal.post {
                val s = atual ?: return@post
                s.esconder()
                atual = null
                s.disableSelf()
            }
        }

        /** [TransmissionService] tells when the video starts and when it stops reaching the goggles. */
        fun transmitir(sim: Boolean) {
            principal.post { transmitindo = sim; acertar() }
        }

        /** Android tells when the captured app leaves the front and when it comes back. */
        fun aparecer(sim: Boolean) {
            // When the cable comes back, this app passes through the front for a moment.
            principal.removeCallbacks(saiuDaFrente)
            if (sim) principal.post { aVista = true; acertar() } else principal.postDelayed(saiuDaFrente, ESPERA_SAIR_MS)
        }

        private fun acertar() {
            val s = atual ?: return
            when {
                !querido || !aVista -> s.esconder()
                !transmitindo -> s.avisar(SEM_OCULOS)
                s.preta == null -> s.mostrar()
                s.escrito == SEM_OCULOS -> s.avisar(0)
            }
        }
    }
}
