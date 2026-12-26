package br.eti.serafim.gogglesutils.liveview

/** A way to receive the H.264 of the goggles, over whichever side of the USB they are on, from whatever runs on them. */
fun interface VideoSource {
    /**
     * Runs on the calling thread until stopped answers true; throws IOException when the
     * goggles fail or go. They are connected once they answer, even if no video comes.
     */
    fun receive(log: (String) -> Unit, onConnected: () -> Unit, onVideo: (ByteArray) -> Unit, stopped: () -> Boolean)
}
