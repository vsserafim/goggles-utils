package br.eti.serafim.gogglesutils.pcsim

import br.eti.serafim.gogglesutils.UiText

/**
 * What [TransmissionService] says: the current state, which the screen shows, and what happened, which goes to the
 * app's diagnostics.
 */
object PcSimLog {
    @Volatile private var diagnostico: (String) -> Unit = {}

    /** What is going on, with the transmission on; null if there is nothing to say. */
    @Volatile var estado: UiText? = null

    /** The video is reaching the goggles. */
    @Volatile var transmitindo = false

    @Volatile var segundo: UiText? = null
    @Volatile var trecho: UiText? = null

    /** What the goggles did with the video in the last second; null for those that do not tell. */
    @Volatile var nosOculos: UiText? = null

    /** Why the transmission did not start, or stopped without anyone asking; null if there is nothing to say. */
    @Volatile var aviso: UiText? = null

    fun ligar(diagnostico: (String) -> Unit) {
        this.diagnostico = diagnostico
    }

    /** Only in the diagnostics, and in English. */
    fun anotar(texto: String) = diagnostico("VTX: $texto")

    /** Logs and shows the reason ([motivo]) why the transmission is not on. */
    fun avisar(motivo: UiText) {
        aviso = motivo
        anotar(motivo.ingles)
    }
}
