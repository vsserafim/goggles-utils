package br.eti.serafim.gogglesutils.pcsim

import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.net.ConnectException
import java.net.InetSocketAddress
import java.net.Socket
import java.net.SocketTimeoutException

/** Sends the video of [fonte] to PC Sim, at [fps] frames per second. */
class Transmitter(private val fonte: FrameSource, private val fps: Int) {
    @Volatile private var socket: Socket? = null
    @Volatile private var ultimoEnvioNs = 0L

    /**
     * Connects, greets, waits for the `R` and sends the frames until the connection drops, always with an exception.
     * [aoConectar] receives the measurements of the stretch and its stream, and [aoSegundo], each second of them.
     */
    fun transmitir(host: String, porta: Int, aoConectar: (TransmissionStats, Fluxo) -> Unit, aoSegundo: (TransmissionStats.Segundo) -> Unit) {
        Socket().use { s ->
            socket = s
            // What waits in the TCP queue is delay in the goggles, and would make a slow cable look good.
            s.sendBufferSize = FILA_DE_ENVIO
            s.tcpNoDelay = true
            conectar(s, InetSocketAddress(host, porta))
            s.soTimeout = PcSim.PRAZO_PRONTO_MS
            s.getOutputStream().write(PcSim.cumprimento(fps))
            val r = s.getInputStream().read()
            if (r != PcSim.PRONTO) {
                throw Falha(
                    if (r < 0) UiText(R.string.pcsim_closed, ingles = "the goggles closed before the R")
                    else UiText(R.string.pcsim_unexpected, r, ingles = "response outside the protocol: $r"),
                )
            }
            fonte.abrir().use { mandar(s, it, aoConectar, aoSegundo) }
        }
    }

    /** Connects, with the failure in words that do not change from one attempt to another, as the local port would. */
    private fun conectar(s: Socket, destino: InetSocketAddress) = try {
        s.connect(destino, PRAZO_CONEXAO_MS)
    } catch (e: SocketTimeoutException) {
        throw Falha(UiText(R.string.pcsim_no_answer, ingles = "the goggles did not respond"), e)
    } catch (e: ConnectException) {
        throw Falha(UiText(R.string.pcsim_refused, ingles = "the goggles refused the connection: open More > PC Sim on them"), e)
    }

    private fun mandar(s: Socket, fluxo: Fluxo, aoConectar: (TransmissionStats, Fluxo) -> Unit, aoSegundo: (TransmissionStats.Segundo) -> Unit) {
        val saida = s.getOutputStream()
        ultimoEnvioNs = System.nanoTime()
        val medidas = TransmissionStats(fps, ultimoEnvioNs)
        aoConectar(medidas, fluxo)
        try {
            while (true) {
                val p = PcSim.pacote(fluxo.proximo())
                saida.write(p)
                ultimoEnvioNs = System.nanoTime()
                medidas.saiu(p.size, ultimoEnvioNs)?.let(aoSegundo)
            }
        } finally {
            ultimoEnvioNs = 0
        }
    }

    /**
     * Whether a send has been stuck for more than 2 s, the timeout of `windows/visor.h`: the goggles vanished without
     * closing the connection.
     */
    fun travou(): Boolean = ultimoEnvioNs.let { it != 0L && System.nanoTime() - it > PRAZO_ENVIO_NS }

    /** Takes down the connection, if there is one, from any thread, and releases whoever is in [transmitir]. */
    fun interromper() {
        runCatching { socket?.close() }
    }

    private companion object {
        const val FILA_DE_ENVIO = 96 * 1024
        const val PRAZO_CONEXAO_MS = 2_000
        const val PRAZO_ENVIO_NS = 2_000_000_000L
    }
}
