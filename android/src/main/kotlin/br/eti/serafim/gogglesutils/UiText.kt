package br.eti.serafim.gogglesutils

import android.content.Context
import java.io.IOException

/**
 * What the screen says, in the user's language: the resource and its values, which can be texts too. With [quantos],
 * the resource is a plural. [ingles] is what goes to the diagnostics, which the developers read; when empty, the text
 * is only for the screen. It does not need Android: only whoever shows it translates it.
 */
class UiText(val id: Int, vararg val valores: Any, val quantos: Int? = null, val ingles: String = "")

/** A failure that shows up on the screen, with its text. The message is the one for the diagnostics, in English. */
open class Falha(val texto: UiText, causa: Throwable? = null) : IOException(texto.ingles, causa)

/** The reason for a failure, to go inside a [UiText]: the text it carries, or what the system said, as it came. */
internal fun motivo(e: Throwable): Any = (e as? Falha)?.texto ?: e.message.toString()

internal fun Context.traduzir(t: UiText): String {
    val valores = t.valores.map { if (it is UiText) traduzir(it) else it }.toTypedArray()
    return if (t.quantos == null) getString(t.id, *valores) else resources.getQuantityString(t.id, t.quantos, *valores)
}
