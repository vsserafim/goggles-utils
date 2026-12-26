package br.eti.serafim.gogglesutils

/** Runs [acao] to the end, keeping for later the interruption that comes in the middle. */
internal fun semInterrupcao(acao: () -> Unit) {
    var interrompida = Thread.interrupted()
    while (true) {
        try {
            acao()
            break
        } catch (_: InterruptedException) {
            interrompida = true
        }
    }
    if (interrompida) Thread.currentThread().interrupt()
}
