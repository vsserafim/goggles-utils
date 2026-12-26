package br.eti.serafim.gogglesutils.pcsim

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.res.ColorStateList
import android.graphics.Color
import android.media.projection.MediaProjectionConfig
import android.media.projection.MediaProjectionManager
import android.net.VpnService
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import android.text.SpannableString
import android.text.style.ForegroundColorSpan
import android.text.style.RelativeSizeSpan
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowManager
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ProgressBar
import android.widget.TextView
import br.eti.serafim.gogglesutils.Cor
import br.eti.serafim.gogglesutils.Funcao
import br.eti.serafim.gogglesutils.LadoALado
import br.eti.serafim.gogglesutils.Pagina
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.abaixo
import br.eti.serafim.gogglesutils.aplicativo
import br.eti.serafim.gogglesutils.botao
import br.eti.serafim.gogglesutils.coluna
import br.eti.serafim.gogglesutils.compartilharDiagnostico
import br.eti.serafim.gogglesutils.dp
import br.eti.serafim.gogglesutils.mudar
import br.eti.serafim.gogglesutils.passo
import br.eti.serafim.gogglesutils.texto
import br.eti.serafim.gogglesutils.traduzir

/** Turning it on, stopping it and what is going on with the transmission to the goggles. */
class PcSimActivity : Activity() {
    private val relogio = Handler(Looper.getMainLooper())
    private lateinit var titulo: TextView
    private lateinit var aviso: TextView

    // With the transmission off.
    private lateinit var desligada: View
    private lateinit var destino: Button
    private lateinit var passos: LinearLayout
    private lateinit var cor: Button

    // With it on.
    private lateinit var ligada: View
    private lateinit var andando: View
    private lateinit var estado: TextView
    private lateinit var medidas: TextView
    private lateinit var voltarAoTouchpad: Button

    private var querTela = false
    private var querTouchpad = false

    override fun onCreate(salvo: Bundle?) {
        super.onCreate(salvo)
        pedindo = false
        PcSimSettings.ler(this)
        titulo = texto(26f, negrito = true).apply { isAccessibilityHeading = true; accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE }
        aviso = texto(16f).apply { setTextColor(Cor.ATENCAO); accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE }
        desligada = parteDesligada()
        ligada = parteLigada()
        setContentView(Pagina(this, coluna().apply {
            addView(titulo)
            addView(aviso, abaixo(10))
            addView(desligada, abaixo(6))
            addView(ligada, abaixo(6))
            addView(LadoALado(
                context,
                botao(15f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply { setOnClickListener { escolherCor() } }.also { cor = it },
                botao(15f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply {
                    setText(R.string.share)
                    setOnClickListener { compartilharDiagnostico { PcSimLog.aviso = UiText(R.string.no_diagnostics) } }
                },
                acima = 12, esticar = false,
            ), abaixo(28))
        }))
        if (aplicativo.falhaPorContar()) PcSimLog.aviso = UiText(R.string.last_failure)
    }

    private fun parteDesligada() = LadoALado(this, preparo(), escolhas(), acima = 24)

    private fun preparo() = coluna().apply {
        destino = botao(15f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply { setOnClickListener { chooseDestination() } }
        passos = coluna()
        addView(destino, abaixo(0))
        addView(passos, abaixo(6))
        showDestination()
    }

    /** The steps are those of what is on the goggles. */
    private fun showDestination() {
        val d = PcSimSettings.destination
        destino.text = getString(R.string.destination_now, d.label)
        passos.removeAllViews()
        // The order matters: without the cable, the goggles do not let OTG be turned on, and without OTG nothing on them
        // reaches this device.
        val last = if (d == Destination.TINKERGLASS) R.string.pcdisplay_step else R.string.pcsim_step_menu
        listOf(R.string.pcsim_step_cable, R.string.pcsim_step_otg, last)
            .forEachIndexed { i, p -> passos.addView(passo(i + 1, getString(p)), abaixo(10)) }
    }

    private fun chooseDestination() {
        val all = Destination.entries
        AlertDialog.Builder(this).setTitle(R.string.destination_title)
            .setSingleChoiceItems(all.map { it.label }.toTypedArray<CharSequence>(), all.indexOf(PcSimSettings.destination)) { d, i ->
                PcSimSettings.choose(this, all[i])
                PcSimLog.aviso = null
                showDestination()
                d.dismiss()
            }.show()
    }

    private fun escolhas() = coluna().apply {
        addView(botao(17f, Cor.DESTAQUE, Color.BLACK).apply {
            setText(R.string.transmit_screen)
            setOnClickListener { querTela = true; querTouchpad = false; pedirPermissoes() }
        }, abaixo(0))
        if (Touchpad.existe) {
            addView(botao(17f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply {
                setText(R.string.transmit_touchpad)
                setOnClickListener { comTouchpad() }
            }, abaixo(12))
            addView(explicacao(R.string.transmit_touchpad_hint), abaixo(6))
        }
        // The video is not in Git: whoever builds without build.sh does not have it.
        if ("test_video.h264" in assets.list("").orEmpty()) {
            addView(botao(17f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply {
                setText(R.string.transmit_test)
                setOnClickListener { querTela = false; querTouchpad = false; pedirPermissoes() }
            }, abaixo(12))
            addView(explicacao(R.string.transmit_test_hint), abaixo(6))
        }
    }

    private fun parteLigada() = coluna().apply {
        estado = texto(17f)
        medidas = texto(15f).apply { setTextColor(Cor.APAGADO) }
        andando = LinearLayout(context).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(ProgressBar(context).apply { indeterminateTintList = ColorStateList.valueOf(Cor.DESTAQUE) }, LinearLayout.LayoutParams(dp(28), dp(28)))
            addView(estado, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f).apply { marginStart = dp(12) })
        }
        voltarAoTouchpad = botao(17f, Cor.DESTAQUE, Color.BLACK).apply {
            setText(R.string.back_to_touchpad)
            setOnClickListener { voltarAoTouchpad() }
        }
        addView(andando, abaixo(14))
        addView(medidas, abaixo(10))
        addView(voltarAoTouchpad, abaixo(24))
        addView(botao(17f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply {
            setText(R.string.stop_transmitting)
            setOnClickListener { TransmissionService.parar(this@PcSimActivity) }
        }, abaixo(12))
    }

    private fun explicacao(o: Int) = texto(15f).apply { setText(o); setTextColor(Cor.APAGADO) }

    /** The extras are for debug, with the fake goggles: they hold until others come. */
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        if (intent.extras != null) setIntent(intent)
    }

    override fun onStart() {
        super.onStart()
        Funcao.PC_SIM.lembrar(this)
    }

    override fun onResume() {
        super.onResume()
        naFrente = true
        atualizar()
    }

    override fun onPause() {
        super.onPause()
        naFrente = false
        relogio.removeCallbacksAndMessages(null)
    }

    override fun onDestroy() {
        pedindo = false
        super.onDestroy()
    }

    private fun atualizar() {
        val rodando = TransmissionService.rodando
        val transmitindo = rodando && PcSimLog.transmitindo
        titulo.mudar(getString(if (transmitindo) R.string.transmitting_title else if (rodando) R.string.connecting_title else R.string.vtx))
        aviso.mudar(PcSimLog.aviso?.let { traduzir(it) }.orEmpty())
        desligada.visibility = if (rodando) View.GONE else View.VISIBLE
        ligada.visibility = if (rodando) View.VISIBLE else View.GONE
        andando.visibility = if (transmitindo) View.GONE else View.VISIBLE
        PcSimLog.estado?.let { estado.mudar(traduzir(it)) }
        medidas.mudar(if (transmitindo) listOfNotNull(PcSimLog.segundo, PcSimLog.nosOculos, PcSimLog.trecho).joinToString("\n") { traduzir(it) } else "")
        voltarAoTouchpad.visibility = if (Touchpad.existe && Touchpad.espelho >= 0) View.VISIBLE else View.GONE
        cor.mudar(getString(R.string.cursor_color_now, getString(PcSimSettings.CORES.first { it.rgb == PcSimSettings.corDoCursor }.nome).lowercase()))
        cor.visibility = if (Touchpad.existe) View.VISIBLE else View.GONE
        if (rodando) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON) else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        relogio.postDelayed(::atualizar, 500)
    }

    private fun comTouchpad() {
        if (!Touchpad.permitido(this)) return explicarAcessibilidade()
        querTela = true
        querTouchpad = true
        pedirPermissoes()
    }

    /** With the transmission already on, goes back to the app that is in the goggles. */
    private fun voltarAoTouchpad() {
        if (!TransmissionService.rodando) return
        if (!Touchpad.permitido(this)) return explicarAcessibilidade()
        Touchpad.pedir(this)
        moveTaskToBack(true)
    }

    /** Before opening Accessibility: there, what is said here is no longer in sight. */
    private fun explicarAcessibilidade() {
        AlertDialog.Builder(this).setTitle(R.string.accessibility_title)
            .setMessage(getString(R.string.accessibility_text, getString(R.string.touchpad_name)))
            .setPositiveButton(R.string.accessibility_open) { _, _ -> startActivity(Intent(Settings.ACTION_ACCESSIBILITY_SETTINGS)) }
            .setNegativeButton(R.string.not_now, null)
            .show()
    }

    /** Those that are missing, one after the other, and then [ligar]. Only PC Sim needs the VPN. */
    private fun pedirPermissoes() {
        PcSimLog.aviso = null
        val pedido = if (PcSimSettings.destination == Destination.VISOR) VpnService.prepare(this) else null
        if (pedido == null) pedirTela() else pedir(pedido, PEDIDO_VPN)
    }

    private fun pedirTela() {
        if (!querTela) return ligar(null)
        val m = getSystemService(MediaProjectionManager::class.java)
        // The whole screen: with a single app, leaving it would leave the goggles without an image. With the
        // touchpad, both work, and the user chooses.
        pedir(when {
            Build.VERSION.SDK_INT < 34 -> m.createScreenCaptureIntent()
            querTouchpad -> m.createScreenCaptureIntent(MediaProjectionConfig.createConfigForUserChoice())
            else -> m.createScreenCaptureIntent(MediaProjectionConfig.createConfigForDefaultDisplay())
        }, PEDIDO_TELA)
    }

    private fun pedir(o: Intent, qual: Int) {
        pedindo = true
        startActivityForResult(o, qual)
    }

    @Deprecated("the replacement is from androidx, which the app does not use")
    override fun onActivityResult(pedido: Int, resultado: Int, dados: Intent?) {
        pedindo = false
        when {
            pedido == PEDIDO_VPN && resultado == RESULT_OK -> pedirTela()
            pedido == PEDIDO_VPN -> PcSimLog.avisar(UiText(R.string.vpn_denied, ingles = "The VPN permission was denied"))
            pedido == PEDIDO_TELA && resultado == RESULT_OK -> ligar(dados)
            pedido == PEDIDO_TELA -> PcSimLog.avisar(UiText(R.string.capture_denied, ingles = "The screen capture was not allowed"))
        }
    }

    private fun ligar(permissaoDaTela: Intent?) {
        if (querTouchpad) Touchpad.pedir(this)
        startService(Intent(this, TransmissionService::class.java).putExtras(intent).putExtra(TransmissionService.PERMISSAO_DA_TELA, permissaoDaTela))
    }

    /** It takes effect right away, also with the transmission on. */
    private fun escolherCor() {
        val nomes = PcSimSettings.CORES.map { c ->
            SpannableString("●   ${getString(c.nome)}").apply { setSpan(ForegroundColorSpan(Color.BLACK or c.rgb), 0, 1, 0); setSpan(RelativeSizeSpan(1.8f), 0, 1, 0) }
        }
        AlertDialog.Builder(this).setTitle(R.string.cursor_color)
            .setSingleChoiceItems(nomes.toTypedArray<CharSequence>(), PcSimSettings.CORES.indexOfFirst { it.rgb == PcSimSettings.corDoCursor }) { d, i ->
                PcSimSettings.escolherCorDoCursor(this, PcSimSettings.CORES[i].rgb)
                d.dismiss()
            }.show()
    }

    companion object {
        private const val PEDIDO_VPN = 1
        private const val PEDIDO_TELA = 2

        /** Whether this is the screen that the user is looking at. */
        var naFrente = false
            private set

        /** Whether there is a request from Android waiting for an answer, on top of this screen. */
        var pedindo = false
            private set
    }
}
