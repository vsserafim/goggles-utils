package br.eti.serafim.gogglesutils.pcsim

import android.content.Intent
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.cable.CablePipe
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import br.eti.serafim.gogglesutils.tinkerglass.LinkPipe
import br.eti.serafim.gogglesutils.tinkerglass.TcpLinkPipe
import java.io.DataInputStream
import java.io.DataOutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

/**
 * Debug only: with the extra `fake_goggles` (`host:port`), the cable is a TCP connection to
 * `testing/fake_goggles.py`, which plays the part of the goggles from RNDIS down. With `fake_tinkerglass`, the
 * Tinkerglass link is one to `testing/fake_tinkerglass.py`.
 */
object SimulatorRoute {
    fun ler(intent: Intent?): (() -> CablePipe)? {
        val destino = intent?.getStringExtra("fake_goggles") ?: return null
        return { CaboTcp(destino.substringBefore(':'), destino.substringAfter(':').toInt()) }
    }

    fun link(intent: Intent?): (() -> LinkPipe)? = intent?.getStringExtra("fake_tinkerglass")?.let { { TcpLinkPipe(it) } }
}

/** Each message goes with a type byte, 0 for control and 1 for bulk, and its size in big-endian. */
private class CaboTcp(host: String, porta: Int) : CablePipe {
    private val socket = Socket().apply { connect(InetSocketAddress(host, porta), 2_000); tcpNoDelay = true }
    private val saida = DataOutputStream(socket.getOutputStream().buffered())
    private val controle = LinkedBlockingQueue<ByteArray>()
    private val bulk = LinkedBlockingQueue<ByteArray>()
    @Volatile private var caiu = false

    init {
        thread(name = "simulated cable") {
            runCatching {
                val e = DataInputStream(socket.getInputStream().buffered())
                while (true) {
                    val fila = if (e.readByte().toInt() == 0) controle else bulk
                    fila.put(ByteArray(e.readInt()).also(e::readFully))
                }
            }
            caiu = true
        }
    }

    @Synchronized
    private fun mandar(tipo: Int, b: ByteArray, n: Int) = try {
        saida.writeByte(tipo)
        saida.writeInt(n)
        saida.write(b, 0, n)
        saida.flush()
    } catch (e: java.io.IOException) {
        throw CaboCaiu(UiText(R.string.cable_gone, ingles = "the fake cable dropped: ${e.message}"))
    }

    private fun tirar(fila: LinkedBlockingQueue<ByteArray>, destino: ByteArray, prazoMs: Int): Int {
        if (caiu) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "the fake cable is gone"))
        return fila.poll(prazoMs.toLong(), TimeUnit.MILLISECONDS)?.let { it.copyInto(destino); it.size } ?: 0
    }

    override fun mandarControle(mensagem: ByteArray) = mandar(0, mensagem, mensagem.size)
    override fun lerControle(destino: ByteArray) = tirar(controle, destino, 0)
    override fun escrever(b: ByteArray, n: Int) = mandar(1, b, n)
    override fun ler(destino: ByteArray, prazoMs: Int) = tirar(bulk, destino, prazoMs)
    override fun close() = socket.close()
}
