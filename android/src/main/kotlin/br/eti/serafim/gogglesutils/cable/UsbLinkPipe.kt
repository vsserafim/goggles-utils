package br.eti.serafim.gogglesutils.cable

import android.hardware.usb.UsbConstants
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbDeviceConnection
import android.hardware.usb.UsbEndpoint
import android.hardware.usb.UsbInterface
import android.hardware.usb.UsbManager
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.tinkerglass.LinkPipe
import java.util.concurrent.atomic.AtomicBoolean

/** The real [LinkPipe]: one of the two USB interfaces on which Tinkerglass serves its control link. */
class UsbLinkPipe private constructor(
    private val conexao: UsbDeviceConnection,
    private val tomada: UsbInterface,
    private val saida: UsbEndpoint,
    private val leituras: UsbReads,
) : LinkPipe {
    private val fechado = AtomicBoolean()

    override fun write(bytes: ByteArray, size: Int) {
        var foram = 0
        while (foram < size) {
            // In pieces that fill their packets, which the goggles see as a single transfer: one large request would
            // need as much memory in a row from the kernel.
            val pedaco = minOf(PEDACO, size - foram)
            val foi = conexao.bulkTransfer(saida, bytes, foram, pedaco, PRAZO_MS)
            if (foi != pedaco) throw CaboCaiu(UiText(R.string.cable_write, foi, pedaco, ingles = "the USB write failed ($foi of $pedaco)"))
            foram += pedaco
        }
    }

    override fun read(into: ByteArray, timeoutMs: Int): Int = leituras.ler(into, timeoutMs)

    override fun close() {
        if (fechado.getAndSet(true)) return
        leituras.fechar()
        UsbGoggles.largar(conexao, tomada)
    }

    companion object {
        private const val PEDACO = 16 * 1024
        private const val PRAZO_MS = 2_000

        /** Class FF/54/01, checked on the goggles through the Windows registry. From the last to the first. */
        private fun doLink(interfaces: List<UsbInterface>) = interfaces
            .filter { it.interfaceClass == UsbConstants.USB_CLASS_VENDOR_SPEC && it.interfaceSubclass == 0x54 && it.interfaceProtocol == 1 }
            .sortedByDescending { it.id }

        /** Whether these goggles are running Tinkerglass, in its USB mode. */
        fun tem(aparelho: UsbDevice) = doLink(List(aparelho.interfaceCount, aparelho::getInterface)).isNotEmpty()

        /**
         * Each interface belongs to a single program, and the Tinkerglass page in the browser only knows how to use the
         * first one: this takes the last one that is free. Never by force, which would drop whoever has it.
         */
        fun abrir(usb: UsbManager, aparelho: UsbDevice, anotar: (String) -> Unit): UsbLinkPipe =
            UsbGoggles.abrir(usb, aparelho, anotar) { conexao, interfaces ->
                val tomada = doLink(interfaces).firstOrNull { conexao.claimInterface(it, false) }
                    ?: throw CaboCaiu(UiText(R.string.link_taken, ingles = "another app is using the goggles: close the Tinkerglass page in the browser"))
                anotar("Tinkerglass link on interface ${tomada.id}")
                val entrada = tomada.bulk(UsbConstants.USB_DIR_IN)
                val saida = tomada.bulk(UsbConstants.USB_DIR_OUT)
                if (entrada == null || saida == null) throw CaboCaiu(UiText(R.string.link_no_bulk, ingles = "one of the bulk endpoints of the Tinkerglass link is missing"))
                UsbLinkPipe(conexao, tomada, saida, UsbReads(usb, aparelho, conexao, entrada))
            }
    }
}
