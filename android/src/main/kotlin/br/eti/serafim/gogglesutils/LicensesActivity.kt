package br.eti.serafim.gogglesutils

import android.app.Activity
import android.os.Bundle

/** The license texts, which the build puts in the APK, as build.gradle.kts says. They are not translated. */
class LicensesActivity : Activity() {
    override fun onCreate(salvo: Bundle?) {
        super.onCreate(salvo)
        setContentView(Pagina(this, coluna().apply {
            addView(texto(26f, negrito = true).apply { setText(R.string.licenses); isAccessibilityHeading = true })
            // When sorted, upper case comes first: the app's own, the notices, and the texts they cite.
            for (nome in assets.list(PASTA).orEmpty().sorted()) {
                addView(texto(17f, negrito = true).apply {
                    text = nome.substringBeforeLast('.')
                    setTextColor(Cor.DESTAQUE)
                    isAccessibilityHeading = true
                }, abaixo(28))
                addView(texto(14f).apply {
                    text = emendar(assets.open("$PASTA/$nome").bufferedReader().use { it.readText() })
                    setTextColor(Cor.APAGADO)
                }, abaixo(8))
            }
        }, duasColunas = false))
    }

    companion object {
        private const val PASTA = "licenses"

        /**
         * A long line, and the break up to the next one, if that one continues the paragraph and does not start
         * something else.
         */
        private val QUEBRA = Regex("""(\S[^\n]{51,})\n[ >]*+(?=[^\n*#|-])""")

        /**
         * The files break their lines at about 80 columns, and on a phone each one would take a line and a half: this
         * joins those of the same paragraph. Only the screen shows them like this; in the APK, they are as they came.
         */
        internal fun emendar(texto: String) = QUEBRA.replace(texto, "$1 ")
    }
}
