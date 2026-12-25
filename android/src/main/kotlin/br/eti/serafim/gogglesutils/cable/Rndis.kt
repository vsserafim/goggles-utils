package br.eti.serafim.gogglesutils.cable

import java.nio.ByteBuffer
import java.nio.ByteOrder

/**
 * The RNDIS messages that the PC exchanges with the goggles, only those the app uses. All in little-endian. What
 * comes from the goggles is only read after its size is checked.
 */
object Rndis {
    /** The header that goes before each Ethernet frame on bulk. */
    const val CABECALHO = 44
    const val TRANSFERENCIA = 16 * 1024

    private const val PACOTE = 1
    private const val INICIALIZAR = 2
    private const val ENCERRAR = 3
    private const val CONSULTAR = 4
    private const val AJUSTAR = 5
    private const val RESPOSTA = 1 shl 31
    private const val OID_FILTRO = 0x0001010E
    private const val OID_MAC = 0x01010102

    /**
     * Directed, multicast, broadcast and promiscuous, as in the macOS client: with it the video of the goggles has
     * already come.
     */
    private const val FILTRO = 0x2f

    /** What the goggles say they accept, in the answer to initialize. */
    data class Limites(val pacotesPorTransferencia: Int, val transferencia: Int)

    fun inicializar(id: Int): ByteArray = mensagem(INICIALIZAR, 24, id) { putInt(1).putInt(0).putInt(TRANSFERENCIA) }

    fun ligarFiltro(id: Int): ByteArray = mensagem(AJUSTAR, 32, id) {
        putInt(OID_FILTRO).putInt(4).putInt(20).putInt(0).putInt(FILTRO)
    }

    fun consultarMac(id: Int): ByteArray = mensagem(CONSULTAR, 28, id) { putInt(OID_MAC) }

    fun encerrar(id: Int): ByteArray = mensagem(ENCERRAR, 12, id) {}

    /** The limits, if [b] is the good answer to initialize [id]; otherwise, null. */
    fun lerInicializado(b: ByteArray, n: Int, id: Int): Limites? {
        if (!respondeu(b, n, INICIALIZAR, id) || n < 40) return null
        val r = le(b)
        return Limites(r.getInt(32), r.getInt(36))
    }

    fun filtroLigado(b: ByteArray, n: Int, id: Int): Boolean = respondeu(b, n, AJUSTAR, id)

    /** The Ethernet address that the goggles give to whoever is at the other end of the cable, or null. */
    fun lerMac(b: ByteArray, n: Int, id: Int): ByteArray? {
        if (!respondeu(b, n, CONSULTAR, id) || n < 24) return null
        val r = le(b)
        val de = r.getInt(20).toLong() + 8
        if (r.getInt(16) != 6 || de < 24 || de + 6 > n) return null
        return b.copyOfRange(de.toInt(), de.toInt() + 6)
    }

    /** Writes the header at the start of [b], for the Ethernet frame of [n] bytes that is already after it. */
    fun cabecalho(b: ByteArray, n: Int) {
        b.fill(0, 0, CABECALHO)
        le(b).putInt(PACOTE).putInt(CABECALHO + n).putInt(CABECALHO - 8).putInt(n)
    }

    /** Calls [acao] with the position and the size of each Ethernet frame in a transfer, which brings one or more. */
    fun cadaQuadro(b: ByteArray, n: Int, acao: (Int, Int) -> Unit) {
        val r = le(b)
        var i = 0
        while (n - i >= CABECALHO) {
            val tamanho = r.getInt(i + 4)
            if (tamanho < CABECALHO || tamanho > n - i) return
            if (r.getInt(i) == PACOTE) {
                val de = r.getInt(i + 8).toLong() + 8
                val dados = r.getInt(i + 12).toLong()
                if (de < CABECALHO || dados < 0 || de + dados > tamanho) return
                acao(i + de.toInt(), dados.toInt())
            }
            i += tamanho
        }
    }

    private fun respondeu(b: ByteArray, n: Int, tipo: Int, id: Int): Boolean {
        if (n < 16 || n > b.size) return false
        val r = le(b)
        return r.getInt(0) == (tipo or RESPOSTA) && r.getInt(4) <= n && r.getInt(8) == id && r.getInt(12) == 0
    }

    private fun mensagem(tipo: Int, tamanho: Int, id: Int, resto: ByteBuffer.() -> Unit): ByteArray =
        ByteArray(tamanho).also { le(it).putInt(tipo).putInt(tamanho).putInt(id).resto() }

    private fun le(b: ByteArray): ByteBuffer = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
}
