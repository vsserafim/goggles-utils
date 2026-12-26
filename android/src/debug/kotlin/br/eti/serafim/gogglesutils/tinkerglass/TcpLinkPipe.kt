package br.eti.serafim.gogglesutils.tinkerglass

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import java.io.IOException
import java.net.InetSocketAddress
import java.net.Socket
import java.net.SocketTimeoutException

/**
 * Debug only: the Tinkerglass link over a TCP connection to `testing/fake_tinkerglass.py`, at [address], a `host:port`.
 * From the emulator, the computer is `10.0.2.2`.
 */
class TcpLinkPipe(address: String) : LinkPipe {
    private val socket = Socket()

    init {
        orDropped {
            socket.connect(InetSocketAddress(address.substringBefore(':'), address.substringAfter(':').toInt()), 2_000)
            socket.tcpNoDelay = true
        }
    }

    override fun write(bytes: ByteArray, size: Int) = orDropped { socket.getOutputStream().write(bytes, 0, size) }

    override fun read(into: ByteArray, timeoutMs: Int): Int {
        val n = orDropped {
            socket.soTimeout = timeoutMs
            try {
                socket.getInputStream().read(into, 0, LinkPipe.READ_SIZE)
            } catch (_: SocketTimeoutException) {
                0
            }
        }
        if (n < 0) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "the simulated link is gone"))
        return n
    }

    override fun close() = socket.close()

    private fun <T> orDropped(action: () -> T) = try {
        action()
    } catch (e: IOException) {
        throw CaboCaiu(UiText(R.string.cable_gone, ingles = "the simulated link dropped: ${e.message}"))
    }
}
