package br.eti.serafim.gogglesutils

import android.annotation.SuppressLint
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

// The colors and the pieces that the screens have in common.

internal object Cor {
    val DESTAQUE = Color.rgb(0x4d, 0xd0, 0xe1)
    val FUNDO = Color.rgb(0x0b, 0x10, 0x16)
    val CARTAO = Color.rgb(0x1a, 0x25, 0x30)
    val CONTORNO = Color.rgb(0x90, 0xa4, 0xae)
    val APAGADO = Color.rgb(0xb0, 0xbe, 0xc5)
    val ATENCAO = Color.rgb(0xff, 0xc1, 0x07)
}

internal fun Context.dp(valor: Int) = (valor * resources.displayMetrics.density).toInt()

internal fun Context.coluna() = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }

internal fun Context.texto(tamanho: Float, negrito: Boolean = false) = TextView(this).apply {
    setTextColor(Color.WHITE)
    textSize = tamanho
    if (negrito) typeface = Typeface.DEFAULT_BOLD
}

internal fun Context.pilula(cor: Int, raio: Int = 28) = GradientDrawable().apply { setColor(cor); cornerRadius = dp(raio).toFloat() }

/** The background of something to tap, with the touch ripple. */
internal fun Context.tocavel(fundo: GradientDrawable, raio: Int = 28) =
    RippleDrawable(ColorStateList.valueOf(Color.argb(80, 255, 255, 255)), fundo, pilula(Color.WHITE, raio))

internal fun Context.botao(tamanho: Float, cor: Int, corDoTexto: Int, contornado: Boolean = false) = Button(this).apply {
    textSize = tamanho
    isAllCaps = false
    setTextColor(corDoTexto)
    minHeight = dp(52)
    minimumHeight = dp(52)
    stateListAnimator = null
    background = tocavel(pilula(cor).apply { if (contornado) setStroke(dp(1), Cor.CONTORNO) })
    setPadding(dp(22), dp(8), dp(22), dp(8))
}

/** A numbered step, of what the user has to do. */
internal fun Context.passo(numero: Int, oQueFazer: String) = LinearLayout(this).apply {
    addView(texto(17f, negrito = true).apply { text = "$numero"; setTextColor(Cor.DESTAQUE) }, LinearLayout.LayoutParams(dp(28), WRAP_CONTENT))
    addView(texto(17f).apply { text = oQueFazer }, LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f))
}

/** Across the full width of a [coluna], [acima] dp below what comes before. */
internal fun Context.abaixo(acima: Int) = LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = dp(acima) }

/** Changes the text only if it is different: the screen updates all the time. With no text, its place goes away. */
internal fun TextView.mudar(novo: String) {
    if (text.toString() != novo) text = novo
    visibility = if (novo.isEmpty()) View.GONE else View.VISIBLE
}

/** The width, in dp, from which the content gets two columns: that of a tablet, or that of a phone on its side. */
private const val DUAS_COLUNAS = 700

/**
 * Two parts side by side, if the width allows it; if not, one below the other, [acima] dp apart. When they are not to
 * stretch ([esticar]), each one keeps its own size, and they only go side by side if both fit whole, in any language.
 */
@SuppressLint("ViewConstructor")
internal class LadoALado(
    context: Context, private val uma: View, private val outra: View, private val acima: Int, private val esticar: Boolean = true,
) : LinearLayout(context) {
    private var deitado: Boolean? = null
    private var sozinha = false

    init {
        isBaselineAligned = false
        addView(uma)
        addView(outra)
    }

    override fun onMeasure(largura: Int, altura: Int) {
        val cabe = MeasureSpec.getSize(largura)
        arrumar(if (esticar) cabe >= context.dp(DUAS_COLUNAS) else inteiras() <= cabe, uma.visibility == GONE)
        super.onMeasure(largura, altura)
    }

    /** The width of both on a single line, with the space between them. */
    private fun inteiras(): Int {
        val livre = MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED)
        return context.dp(ENTRE) + listOf(uma, outra).filter { it.visibility != GONE }.sumOf { it.measure(livre, livre); it.measuredWidth }
    }

    /** Without [uma] on the screen, [outra] is alone ([so]), and takes its place. */
    private fun arrumar(lado: Boolean, so: Boolean) {
        if (lado == deitado && so == sozinha) return
        deitado = lado
        sozinha = so
        orientation = if (lado) HORIZONTAL else VERTICAL
        uma.layoutParams = parte(lado)
        outra.layoutParams = parte(lado).apply {
            when {
                so -> Unit
                lado -> marginStart = context.dp(if (esticar) 24 else ENTRE)
                else -> topMargin = context.dp(acima)
            }
        }
    }

    private fun parte(lado: Boolean) = when {
        !esticar -> LayoutParams(WRAP_CONTENT, WRAP_CONTENT)
        lado -> LayoutParams(0, MATCH_PARENT, 1f)
        else -> LayoutParams(MATCH_PARENT, WRAP_CONTENT)
    }

    private companion object {
        const val ENTRE = 12
    }
}

/**
 * A page that scrolls, with [conteudo] in the middle, away from the bars and the camera, and without lines too wide
 * to read. It only gets wider on a tablet if it is one of two columns ([duasColunas]).
 */
@SuppressLint("ViewConstructor")
internal class Pagina(context: Context, conteudo: View, private val duasColunas: Boolean = true) : ScrollView(context) {
    init {
        setBackgroundColor(Cor.FUNDO)
        isFillViewport = true
        clipToPadding = false
        addView(FrameLayout(context).apply { addView(conteudo, FrameLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT, Gravity.CENTER_VERTICAL)) })
    }

    override fun onApplyWindowInsets(insets: WindowInsets): WindowInsets {
        requestLayout()
        return insets
    }

    @Suppress("DEPRECATION") // the way that works from Android 10 on
    override fun onMeasure(largura: Int, altura: Int) {
        val i = rootWindowInsets
        val cabe = MeasureSpec.getSize(largura) - 2 * context.dp(MARGEM)
        val sobra = context.dp(MARGEM) + maxOf(0, cabe - context.dp(if (duasColunas && cabe >= context.dp(DUAS_COLUNAS)) LARGA else ESTREITA)) / 2
        setPadding(
            maxOf(sobra, (i?.systemWindowInsetLeft ?: 0) + context.dp(12)), (i?.systemWindowInsetTop ?: 0) + context.dp(20),
            maxOf(sobra, (i?.systemWindowInsetRight ?: 0) + context.dp(12)), (i?.systemWindowInsetBottom ?: 0) + context.dp(20),
        )
        super.onMeasure(largura, altura)
    }

    private companion object {
        const val MARGEM = 24
        const val ESTREITA = 600
        const val LARGA = 1000
    }
}
