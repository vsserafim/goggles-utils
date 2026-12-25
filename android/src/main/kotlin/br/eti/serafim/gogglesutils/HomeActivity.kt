package br.eti.serafim.gogglesutils

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import br.eti.serafim.gogglesutils.pcsim.TransmissionService

/** The choice between the two functions, for whoever opens the app from its icon. */
class HomeActivity : Activity() {
    private lateinit var transmitindo: TextView
    private lateinit var aviso: TextView

    override fun onCreate(salvo: Bundle?) {
        super.onCreate(salvo)
        transmitindo = texto(15f, negrito = true).apply { setText(R.string.start_transmitting); setTextColor(Cor.DESTAQUE) }
        aviso = texto(15f).apply { setTextColor(Cor.ATENCAO); accessibilityLiveRegion = View.ACCESSIBILITY_LIVE_REGION_POLITE }
        setContentView(Pagina(this, coluna().apply {
            addView(texto(28f, negrito = true).apply { setText(R.string.app_name); isAccessibilityHeading = true })
            addView(aviso, abaixo(12))
            addView(LadoALado(
                context,
                cartao(R.string.liveview, R.string.start_liveview, Funcao.LIVEVIEW),
                cartao(R.string.pcsim_vtx, R.string.start_pcsim, Funcao.PC_SIM, transmitindo),
                acima = 14,
            ), abaixo(20))
            addView(texto(15f).apply {
                setText(R.string.start_attach)
                setTextColor(Cor.APAGADO)
            }, abaixo(20))
            addView(botao(15f, Color.TRANSPARENT, Color.WHITE, contornado = true).apply {
                setText(R.string.share)
                setOnClickListener { compartilharDiagnostico { aviso.mudar(getString(R.string.no_diagnostics)) } }
            }, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { topMargin = dp(20) })
            addView(LadoALado(
                context,
                texto(13f).apply {
                    text = getString(R.string.version, packageManager.getPackageInfo(packageName, 0).versionName)
                    setTextColor(Cor.APAGADO)
                    gravity = Gravity.CENTER_VERTICAL
                    minHeight = dp(52) // that of the button beside it
                },
                botao(13f, Color.TRANSPARENT, Cor.DESTAQUE).apply {
                    setText(R.string.licenses)
                    setOnClickListener { startActivity(Intent(context, LicensesActivity::class.java)) }
                },
                acima = 0, esticar = false,
            ), abaixo(8))
        }))
        aviso.mudar(if (aplicativo.falhaPorContar()) getString(R.string.last_failure) else "")
    }

    override fun onResume() {
        super.onResume()
        transmitindo.visibility = if (TransmissionService.rodando) View.VISIBLE else View.GONE
    }

    private fun cartao(titulo: Int, descricao: Int, funcao: Funcao, estado: View? = null) = coluna().apply {
        background = tocavel(pilula(Cor.CARTAO, 16), 16)
        setPadding(dp(20), dp(18), dp(20), dp(18))
        addView(texto(20f, negrito = true).apply { setText(titulo) })
        addView(texto(16f).apply { setText(descricao); setTextColor(Cor.APAGADO) }, abaixo(4))
        estado?.let { addView(it, abaixo(8)) }
        isFocusable = true
        setOnClickListener { startActivity(Intent(this@HomeActivity, funcao.tela)) }
        accessibilityDelegate = object : View.AccessibilityDelegate() {
            override fun onInitializeAccessibilityNodeInfo(host: View, info: AccessibilityNodeInfo) {
                super.onInitializeAccessibilityNodeInfo(host, info)
                info.className = Button::class.java.name
            }
        }
    }
}
