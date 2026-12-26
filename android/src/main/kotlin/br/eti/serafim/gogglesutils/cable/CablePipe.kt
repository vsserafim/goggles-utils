package br.eti.serafim.gogglesutils.cable

import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable

/** The way to the goggles' RNDIS function, or to whatever plays their part in the tests. The failures are [CaboCaiu]. */
interface CablePipe : Closeable {
    /** Sends an RNDIS control message. */
    fun mandarControle(mensagem: ByteArray)

    /** Reads the control response, if there is one, and returns its size, or 0 if there is none yet. */
    fun lerControle(destino: ByteArray): Int

    /** Sends [n] bytes of [b], which needs one spare byte after them. */
    fun escrever(b: ByteArray, n: Int)

    /** Reads one transfer, and returns its size, or 0 if nothing arrived in time. */
    fun ler(destino: ByteArray, prazoMs: Int): Int
}

/** The cable came out, or the goggles stopped answering over it: everything is done again from the start. */
open class CaboCaiu(texto: UiText) : Falha(texto)
