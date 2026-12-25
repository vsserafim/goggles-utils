package br.eti.serafim.gogglesutils

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.w3c.dom.Element
import java.io.File
import javax.xml.parsers.DocumentBuilderFactory

/**
 * The translations, read from disk: a missing text would show up in English, and a `%1$s` missing or swapped would
 * crash the screen only in that language. It applies to the folders that exist.
 */
class TranslationsTest {
    /** The forms of a text: a single one, or those of a plural, by quantity. */
    private class Entrada(val plural: Boolean, val traduzivel: Boolean, val formas: Map<String, String>)

    private val res = File("src/main/res")
    private val ingles = ler(File(res, "values/strings.xml"))
    private val linguas = res.listFiles()!!.filter { it.name.startsWith("values-") && File(it, "strings.xml").isFile }
        .associate { it.name.removePrefix("values-") to ler(File(it, "strings.xml")) }

    private fun filhos(e: Element) = List(e.childNodes.length, e.childNodes::item).filterIsInstance<Element>()

    private fun ler(arquivo: File) = filhos(DocumentBuilderFactory.newInstance().newDocumentBuilder().parse(arquivo).documentElement)
        .groupBy { it.getAttribute("name") }.mapValues { (nome, iguais) ->
            val e = iguais.singleOrNull() ?: throw AssertionError("$arquivo has more than one $nome")
            val plural = e.tagName == "plurals"
            Entrada(plural, e.getAttribute("translatable") != "false",
                if (plural) filhos(e).associate { it.getAttribute("quantity") to it.textContent } else mapOf("" to e.textContent))
        }

    /** The `%1$s` of a text, in order: each one with its number and its type, and as many times as it likes. */
    private fun valores(texto: String) = VALOR.findAll(texto).map { it.value }.toSortedSet().toList()

    private fun emCadaTraducao(conferir: (lingua: String, nome: String, original: Entrada, traducao: Entrada) -> Unit) =
        linguas.forEach { (lingua, textos) ->
            for ((nome, traducao) in textos) conferir(lingua, nome, ingles[nome] ?: continue, traducao)
        }

    @Test
    fun `each language has the same texts as English`() {
        assertTrue("Portuguese is missing in $linguas", "pt" in linguas)
        val pedidos = ingles.filterValues { it.traduzivel }.keys
        for ((lingua, textos) in linguas) {
            assertEquals("missing in values-$lingua", emptySet<String>(), pedidos - textos.keys)
            assertEquals("left over in values-$lingua", emptySet<String>(), textos.keys - pedidos)
        }
    }

    @Test
    fun `each text has the same values as English, in every plural form`() {
        for ((nome, original) in ingles) for ((quantidade, forma) in original.formas) {
            assertEquals("$nome $quantidade, in English", valores(original.formas.values.last()), valores(forma))
            assertEquals("$nome $quantidade has a % with no number", forma.count { it == '%' }, VALOR.findAll(forma).count())
        }
        emCadaTraducao { lingua, nome, original, traducao ->
            assertEquals("$nome is a plural, in $lingua", original.plural, traducao.plural)
            for ((quantidade, forma) in traducao.formas) {
                assertEquals("$nome $quantidade, in $lingua", valores(original.formas.values.last()), valores(forma))
                assertEquals("$nome $quantidade, in $lingua, has a % with no number", forma.count { it == '%' }, VALOR.findAll(forma).count())
            }
        }
    }

    @Test
    fun `each plural has the quantities the language uses`() = emCadaTraducao { lingua, nome, original, traducao ->
        if (original.plural) {
            val faltam = (QUANTIDADES[lingua.substringBefore('-')] ?: setOf("one", "other")) - traducao.formas.keys
            assertEquals("$nome, em $lingua", emptySet<String>(), faltam)
        }
    }

    /** Missing from one of the two lists, the language does not go into the APK, or Android does not offer it. */
    @Test
    fun `each language is in the Android picker and in the build`() {
        val seletor = File(res, "xml/locales_config.xml").readText()
        val build = File("build.gradle.kts").readText().substringAfter("localeFilters").substringBefore('\n')
        for (lingua in linguas.keys) {
            assertTrue("$lingua in locales_config.xml", "\"${lingua.replace("-r", "-")}\"" in seletor)
            assertTrue("$lingua in the localeFilters of build.gradle.kts", "\"$lingua\"" in build)
        }
    }

    private companion object {
        val VALOR = Regex("""%\d+\$[\d.]*[a-zA-Z]""")

        /** The languages with more forms than "one" and "other". */
        val QUANTIDADES = mapOf("pl" to setOf("one", "few", "many", "other"))
    }
}
