package br.eti.serafim.gogglesutils.cable

import android.hardware.usb.UsbConstants
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbDeviceConnection
import android.hardware.usb.UsbEndpoint
import android.hardware.usb.UsbInterface
import android.hardware.usb.UsbManager
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.util.concurrent.atomic.AtomicBoolean

/** The real [CablePipe]: the RNDIS function of the goggles, taken by the app, without root. */
class UsbCablePipe private constructor(
    private val conexao: UsbDeviceConnection,
    private val controle: UsbInterface,
    private val dados: UsbInterface,
    private val saida: UsbEndpoint,
    private val leituras: UsbReads,
) : CablePipe {
    private val fechado = AtomicBoolean()

    override fun mandarControle(mensagem: ByteArray) {
        val n = conexao.controlTransfer(PARA_A_INTERFACE, 0, 0, controle.id, mensagem, mensagem.size, PRAZO_MS)
        if (n != mensagem.size) throw CaboCaiu(UiText(R.string.cable_control, n, ingles = "the USB control message could not be sent ($n)"))
    }

    override fun lerControle(destino: ByteArray): Int =
        conexao.controlTransfer(DA_INTERFACE, 1, 0, controle.id, destino, destino.size, PRAZO_MS).coerceAtLeast(0)

    override fun escrever(b: ByteArray, n: Int) {
        // A transfer that fills the last USB packet does not show where it ends: one more byte goes, as Linux's
        // usbnet does. The real size is in the RNDIS header.
        val total = if (n % saida.maxPacketSize == 0) n + 1 else n
        if (total > n) b[n] = 0
        val foi = conexao.bulkTransfer(saida, b, total, PRAZO_MS)
        if (foi != total) throw CaboCaiu(UiText(R.string.cable_write, foi, total, ingles = "the USB write failed ($foi of $total)"))
    }

    override fun ler(destino: ByteArray, prazoMs: Int): Int = leituras.ler(destino, prazoMs)

    override fun close() {
        if (fechado.getAndSet(true)) return
        leituras.fechar()
        UsbGoggles.largar(conexao, dados, controle)
    }

    companion object {
        private const val PARA_A_INTERFACE = 0x21
        private const val DA_INTERFACE = 0xA1
        private const val PRAZO_MS = 1_000

        /** Opens the goggles, and logs their interfaces and whose they were. */
        fun abrir(usb: UsbManager, aparelho: UsbDevice, anotar: (String) -> Unit): UsbCablePipe =
            UsbGoggles.abrir(usb, aparelho, anotar) { conexao, interfaces -> tomar(usb, aparelho, conexao, interfaces, anotar) }

        private fun tomar(
            usb: UsbManager, aparelho: UsbDevice, conexao: UsbDeviceConnection, interfaces: List<UsbInterface>, anotar: (String) -> Unit,
        ): UsbCablePipe {
            // Class E0/01/03 is RNDIS, checked on the goggles through the Windows registry.
            val controle = interfaces.firstOrNull {
                it.interfaceClass == UsbConstants.USB_CLASS_WIRELESS_CONTROLLER && it.interfaceSubclass == 1 && it.interfaceProtocol == 3
            } ?: throw CaboCaiu(UiText(R.string.cable_no_rndis, ingles = "the goggles do not show the RNDIS function on USB"))
            val dados = interfaces.firstOrNull { it.interfaceClass == UsbConstants.USB_CLASS_CDC_DATA && it.endpointCount >= 2 }
                ?: throw CaboCaiu(UiText(R.string.cable_no_rndis_data, ingles = "the goggles do not show the RNDIS data on USB"))
            val entrada = dados.bulk(UsbConstants.USB_DIR_IN)
            val saida = dados.bulk(UsbConstants.USB_DIR_OUT)
            if (entrada == null || saida == null) throw CaboCaiu(UiText(R.string.cable_no_bulk, ingles = "one of the RNDIS bulk endpoints is missing"))
            // The control one first: taken from the system driver, it frees both.
            for (i in listOf(controle, dados)) {
                val solta = conexao.claimInterface(i, false)
                if (!solta && !conexao.claimInterface(i, true)) {
                    throw CaboCaiu(UiText(R.string.cable_taken, ingles = "another app is using the goggles: close DJI Fly and similar apps"))
                }
                anotar("interface ${i.id} " + if (solta) "free" else "taken from the system driver")
            }
            return UsbCablePipe(conexao, controle, dados, saida, UsbReads(usb, aparelho, conexao, entrada))
        }
    }
}

/** The bulk endpoint of this interface in one direction, or null. */
internal fun UsbInterface.bulk(direcao: Int): UsbEndpoint? =
    List(endpointCount, ::getEndpoint).firstOrNull { it.type == UsbConstants.USB_ENDPOINT_XFER_BULK && it.direction == direcao }
