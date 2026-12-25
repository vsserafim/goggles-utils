package br.eti.serafim.gogglesutils.pcsim

import android.content.Intent
import br.eti.serafim.gogglesutils.cable.CablePipe

/** In release, the cable is always that of the goggles. */
object SimulatorRoute {
    fun ler(@Suppress("UNUSED_PARAMETER") intent: Intent?): (() -> CablePipe)? = null
}
