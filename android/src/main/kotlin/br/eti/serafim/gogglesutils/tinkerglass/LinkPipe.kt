package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import java.io.Closeable

/**
 * What carries the frames of [Link], or whatever plays its part in the tests. It fails with
 * [CaboCaiu], and then everything is done again from the start.
 */
interface LinkPipe : Closeable {
    /** Sends one whole frame, the first [size] bytes of [bytes]. */
    fun write(bytes: ByteArray, size: Int)

    /** Reads what arrived, up to [READ_SIZE] bytes, and returns how many, or 0 if nothing came in time. */
    fun read(into: ByteArray, timeoutMs: Int): Int

    companion object {
        const val READ_SIZE = 16 * 1024
    }
}

/** It was not the cable, but Tinkerglass on the other end of it. It is worth trying again too. */
class LinkDropped(text: UiText) : CaboCaiu(text)

/** Trying again would give the same: the goggles lack something, or the two sides do not speak the same protocol. */
class Refused(text: UiText) : Falha(text)

/** Whoever wears the goggles closed what was open on them. */
class ClosedOnGoggles(text: UiText) : Falha(text)
