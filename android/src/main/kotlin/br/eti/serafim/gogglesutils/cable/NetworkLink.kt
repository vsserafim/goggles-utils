package br.eti.serafim.gogglesutils.cable

import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable

/**
 * The network of the goggles on top of [CablePipe]: it opens the RNDIS session, finds their Ethernet address through
 * ARP and carries the IP packets between `192.168.60.1`, this device, and `192.168.60.2`, the goggles. Nothing that
 * is not between these two gets through, in either direction.
 */
class NetworkLink(private val cabo: CablePipe, private val anotar: (String) -> Unit = {}) : Closeable {
    private var macDaqui = ByteArray(6)
    private var macOculos = ByteArray(6)
    private val recebido = ByteArray(Rndis.TRANSFERENCIA)
    private var pedido = 0
    private var fechado = false

    /** Opens the network and finds the goggles. When [parou] says yes, it returns without finding them. */
    fun abrir(parou: () -> Boolean = { false }) {
        val limites = pedir(Rndis::inicializar, Rndis::lerInicializado) ?: throw CaboCaiu(UiText(R.string.rndis_not_started, ingles = "RNDIS did not start"))
        macDaqui = pedir(Rndis::consultarMac, Rndis::lerMac) ?: throw CaboCaiu(UiText(R.string.rndis_no_address, ingles = "RNDIS did not give the address"))
        pedir(Rndis::ligarFiltro) { b, n, id -> if (Rndis.filtroLigado(b, n, id)) true else null }
            ?: throw CaboCaiu(UiText(R.string.rndis_no_reception, ingles = "RNDIS did not turn on reception"))
        anotar("goggles network open: up to ${limites.pacotesPorTransferencia} packets and ${limites.transferencia} bytes per transfer")
        acharOculos(parou)
    }

    private fun <T : Any> pedir(mensagem: (Int) -> ByteArray, ler: (ByteArray, Int, Int) -> T?): T? {
        val id = ++pedido
        cabo.mandarControle(mensagem(id))
        val b = ByteArray(1024)
        repeat(TENTATIVAS_CONTROLE) {
            Thread.sleep(ESPERA_CONTROLE_MS)
            ler(b, cabo.lerControle(b), id)?.let { return it }
        }
        return null
    }

    private fun acharOculos(parou: () -> Boolean) {
        val fim = System.nanoTime() + PRAZO_ARP_NS
        while (!parou()) {
            if (System.nanoTime() > fim) throw CaboCaiu(UiText(R.string.goggles_silent, OCULOS, ingles = "the goggles did not respond at $OCULOS over the cable"))
            mandarArp(ARP_PEDIDO, DIFUSAO)
            val n = cabo.ler(recebido, PRAZO_LEITURA_MS)
            var achou = false
            Rndis.cadaQuadro(recebido, n) { de, t -> if (tratarArp(de, t)) achou = true }
            if (!achou) continue
            anotar("goggles found at $OCULOS over the cable")
            // They may not know this side yet, and would lose the first packet.
            return mandarArp(ARP_RESPOSTA, macOculos)
        }
    }

    /** Sends the IP packet of [n] bytes that is in [b] starting at [LUGAR_DO_IP]. */
    fun mandarIp(b: ByteArray, n: Int) {
        if (n < 20 || (b[LUGAR_DO_IP].toInt() shr 4) != 4 || !igual(b, LUGAR_DO_IP + 16, IP_OCULOS)) return
        mandarQuadro(b, macOculos, TIPO_IP, ETHERNET + n)
    }

    /** Reads one transfer, answers ARP and delivers each IP packet: the buffer, where it starts and its size. */
    fun receber(prazoMs: Int = PRAZO_LEITURA_MS, aoChegar: (ByteArray, Int, Int) -> Unit) {
        val n = cabo.ler(recebido, prazoMs)
        Rndis.cadaQuadro(recebido, n) { de, t ->
            val ip = de + ETHERNET
            if (tratarArp(de, t) || t < ETHERNET + 20 || tipo(de) != TIPO_IP) return@cadaQuadro
            if (igual(recebido, ip + 12, IP_OCULOS) && igual(recebido, ip + 16, IP_DAQUI)) {
                aoChegar(recebido, ip, t - ETHERNET)
            }
        }
    }

    /** Learns the address of the goggles and answers their request. Returns whether it was an ARP of theirs. */
    private fun tratarArp(de: Int, t: Int): Boolean {
        val arp = de + ETHERNET
        if (t < ETHERNET + 28 || tipo(de) != TIPO_ARP || !igual(recebido, arp + 14, IP_OCULOS)) return false
        macOculos = recebido.copyOfRange(arp + 8, arp + 14)
        if (recebido[arp + 7].toInt() == ARP_PEDIDO && igual(recebido, arp + 24, IP_DAQUI)) {
            mandarArp(ARP_RESPOSTA, macOculos)
        }
        return true
    }

    private fun mandarArp(operacao: Int, para: ByteArray) {
        val b = ByteArray(LUGAR_DO_IP + 28 + 1)
        byteArrayOf(0, 1, 8, 0, 6, 4, 0, operacao.toByte()).copyInto(b, LUGAR_DO_IP)
        macDaqui.copyInto(b, LUGAR_DO_IP + 8)
        IP_DAQUI.copyInto(b, LUGAR_DO_IP + 14)
        if (operacao == ARP_RESPOSTA) para.copyInto(b, LUGAR_DO_IP + 18)
        IP_OCULOS.copyInto(b, LUGAR_DO_IP + 24)
        mandarQuadro(b, para, TIPO_ARP, ETHERNET + 28)
    }

    @Synchronized
    private fun mandarQuadro(b: ByteArray, para: ByteArray, tipo: Int, n: Int) {
        if (fechado) return
        para.copyInto(b, Rndis.CABECALHO)
        macDaqui.copyInto(b, Rndis.CABECALHO + 6)
        b[Rndis.CABECALHO + 12] = (tipo shr 8).toByte()
        b[Rndis.CABECALHO + 13] = tipo.toByte()
        Rndis.cabecalho(b, n)
        cabo.escrever(b, Rndis.CABECALHO + n)
    }

    private fun tipo(de: Int) = (recebido[de + 12].toInt() and 0xff shl 8) or (recebido[de + 13].toInt() and 0xff)

    private fun igual(b: ByteArray, de: Int, ip: ByteArray) = ip.indices.all { b[de + it] == ip[it] }

    /** Closes with no send under way. The caller has already stopped the [receber] thread. */
    @Synchronized
    override fun close() {
        fechado = true
        runCatching { cabo.mandarControle(Rndis.encerrar(++pedido)) }
        cabo.close()
    }

    companion object {
        const val OCULOS = "192.168.60.2"
        private const val ETHERNET = 14

        /** Where the IP packet goes in the buffer of [mandarIp], with room before it for the headers. */
        const val LUGAR_DO_IP = Rndis.CABECALHO + ETHERNET
        private const val TIPO_IP = 0x0800
        private const val TIPO_ARP = 0x0806
        private const val ARP_PEDIDO = 1
        private const val ARP_RESPOSTA = 2
        private const val TENTATIVAS_CONTROLE = 25
        private const val ESPERA_CONTROLE_MS = 20L
        private const val PRAZO_ARP_NS = 5_000_000_000L
        private const val PRAZO_LEITURA_MS = 250
        private val DIFUSAO = ByteArray(6) { -1 }
        private val IP_DAQUI = byteArrayOf(192.toByte(), 168.toByte(), 60, 1)
        private val IP_OCULOS = byteArrayOf(192.toByte(), 168.toByte(), 60, 2)
    }
}
