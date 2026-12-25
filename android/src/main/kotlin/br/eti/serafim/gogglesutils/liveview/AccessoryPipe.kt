package br.eti.serafim.gogglesutils.liveview

import java.io.Closeable

/**
 * The cable when the goggles command the USB and the phone is their accessory. The real
 * one is AndroidAccessoryPipe; the simulated goggles are the other.
 */
interface AccessoryPipe : Closeable {
    /** Hands over bytes to send, in order. Never waits for the goggles to collect them. */
    fun write(bytes: ByteArray)

    /** The next transfer from the goggles, or null when none arrived in time; IOException once the cable fails. */
    fun read(timeoutMs: Int): ByteArray?
}
