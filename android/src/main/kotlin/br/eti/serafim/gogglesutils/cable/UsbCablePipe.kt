package br.eti.serafim.gogglesutils.cable

import android.hardware.usb.UsbConstants
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbDeviceConnection
import android.hardware.usb.UsbEndpoint
import android.hardware.usb.UsbInterface
import android.hardware.usb.UsbManager
import android.hardware.usb.UsbRequest
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.motivo
import java.nio.ByteBuffer
import java.util.concurrent.Semaphore
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException
import java.util.concurrent.atomic.AtomicBoolean

/** The real [CablePipe]: the RNDIS function of the goggles, taken by the app, without root. */
class UsbCablePipe private constructor(
    private val usb: UsbManager,
    private val aparelho: UsbDevice,
    private val conexao: UsbDeviceConnection,
    private val controle: UsbInterface,
    private val dados: UsbInterface,
    private val saida: UsbEndpoint,
    entrada: UsbEndpoint,
) : CablePipe {
    // A few read requests always in the queue: the goggles never wait for the app, and the wait timing out does not
    // cancel the request, as the timeout of bulkTransfer would, losing what was arriving.
    private val leituras = List(LEITURAS_NA_FILA) {
        UsbRequest().apply {
            initialize(conexao, entrada)
            clientData = ByteBuffer.allocateDirect(Rndis.TRANSFERENCIA)
        }
    }
    private var vazias = 0
    private val fechado = AtomicBoolean()

    init {
        leituras.forEach(::enfileirar)
    }

    private fun enfileirar(r: UsbRequest) {
        val b = r.clientData as ByteBuffer
        b.clear()
        if (!r.queue(b)) throw CaboCaiu(UiText(R.string.cable_queue, ingles = "the USB read could not be queued"))
    }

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

    override fun ler(destino: ByteArray, prazoMs: Int): Int {
        val r = try {
            conexao.requestWait(prazoMs.toLong())
        } catch (e: TimeoutException) {
            conferirPresenca()
            return 0
        } ?: throw CaboCaiu(UiText(R.string.cable_read, ingles = "the USB read failed"))
        val b = r.clientData as ByteBuffer
        b.flip()
        val n = minOf(b.remaining(), destino.size)
        b.get(destino, 0, n)
        // A request that ends in an error comes back empty and right away: many in a row are the cable, and not the
        // network.
        vazias = if (n == 0) vazias + 1 else 0
        if (vazias > VAZIAS_DEMAIS) throw CaboCaiu(UiText(R.string.cable_empty, ingles = "the USB read keeps coming back empty"))
        if (n == 0) conferirPresenca()
        enfileirar(r)
        return n
    }

    private fun conferirPresenca() {
        if (aparelho.deviceName !in usb.deviceList) throw CaboCaiu(UiText(R.string.cable_gone, ingles = "the goggles disconnected from USB"))
    }

    override fun close() {
        if (fechado.getAndSet(true)) return
        leituras.forEach { it.cancel(); it.close() }
        // Releasing also gives the interface back to the system driver, if it was the driver's.
        conexao.releaseInterface(dados)
        conexao.releaseInterface(controle)
        conexao.close()
        livre.release()
    }

    companion object {
        private const val DJI = 0x2CA3
        private const val OCULOS = 0x0020
        private const val PARA_A_INTERFACE = 0x21
        private const val DA_INTERFACE = 0xA1
        private const val PRAZO_MS = 1_000
        private const val LEITURAS_NA_FILA = 8
        private const val VAZIAS_DEMAIS = 50
        private const val ESPERA_VEZ_S = 3L

        /** One function at a time on the cable: the one that opens it waits for the other to finish closing it. */
        private val livre = Semaphore(1)

        fun achar(usb: UsbManager): UsbDevice? =
            usb.deviceList.values.firstOrNull { it.vendorId == DJI && it.productId == OCULOS }

        /**
         * Why [achar] did not find them. With OTG off, the goggles are the USB host, and the device is their
         * accessory. It only holds when they are not in the list: Android keeps the accessory after they switch
         * sides.
         */
        fun porQueNaoAchou(usb: UsbManager): UiText {
            if (usb.accessoryList.orEmpty().any { it.manufacturer == "DJI" }) {
                return UiText(R.string.state_usb_host, ingles = "The goggles are the USB host, with OTG Wired Connection off")
            }
            val outros = usb.deviceList.values.joinToString { "%04x:%04x".format(it.vendorId, it.productId) }
            if (outros.isEmpty()) return UiText(R.string.state_no_goggles, ingles = "No goggles on USB")
            return UiText(R.string.state_no_goggles_others, outros, ingles = "No goggles on USB, only $outros")
        }

        /**
         * Logs what Android sees on the cable. The log is made to be shared: the number that identifies the goggles,
         * which comes after a dash in their name, is left out.
         */
        fun descrever(usb: UsbManager, anotar: (String) -> Unit) {
            val aparelhos = usb.deviceList.values
            if (aparelhos.isEmpty()) anotar("no USB device with this one as the host")
            for (a in aparelhos) {
                anotar("USB device %04x:%04x, %s".format(a.vendorId, a.productId, a.productName?.substringBefore('-') ?: "no name"))
            }
            // This one may be left over from before the goggles switched sides.
            usb.accessoryList?.forEach { anotar("Android lists as an accessory: ${it.manufacturer} ${it.model}") }
        }

        private fun descrever(i: UsbInterface) = "  interface %d, class %02x/%02x/%02x, endpoints [%s]".format(
            i.id, i.interfaceClass, i.interfaceSubclass, i.interfaceProtocol,
            List(i.endpointCount, i::getEndpoint).joinToString { "%02x/type %d/%d".format(it.address, it.type, it.maxPacketSize) })

        /** Opens the goggles, and logs their interfaces and whose they were. */
        fun abrir(usb: UsbManager, aparelho: UsbDevice, anotar: (String) -> Unit): UsbCablePipe {
            if (!livre.tryAcquire(ESPERA_VEZ_S, TimeUnit.SECONDS)) throw CaboCaiu(UiText(R.string.cable_busy, ingles = "the other function of this app is still using the cable"))
            try {
                return tomar(usb, aparelho, anotar)
            } catch (e: Throwable) {
                livre.release()
                throw e
            }
        }

        private fun tomar(usb: UsbManager, aparelho: UsbDevice, anotar: (String) -> Unit): UsbCablePipe {
            val interfaces = List(aparelho.interfaceCount, aparelho::getInterface)
            anotar("goggles on USB, with ${aparelho.configurationCount} configuration(s) and ${interfaces.size} interfaces")
            interfaces.forEach { anotar(descrever(it)) }
            // Class E0/01/03 is RNDIS, checked on the goggles through the Windows registry.
            val controle = interfaces.firstOrNull {
                it.interfaceClass == UsbConstants.USB_CLASS_WIRELESS_CONTROLLER && it.interfaceSubclass == 1 && it.interfaceProtocol == 3
            } ?: throw CaboCaiu(UiText(R.string.cable_no_rndis, ingles = "the goggles do not show the RNDIS function on USB"))
            val dados = interfaces.firstOrNull { it.interfaceClass == UsbConstants.USB_CLASS_CDC_DATA && it.endpointCount >= 2 }
                ?: throw CaboCaiu(UiText(R.string.cable_no_rndis_data, ingles = "the goggles do not show the RNDIS data on USB"))
            val bulk = List(dados.endpointCount, dados::getEndpoint).filter { it.type == UsbConstants.USB_ENDPOINT_XFER_BULK }
            val entrada = bulk.firstOrNull { it.direction == UsbConstants.USB_DIR_IN }
            val saida = bulk.firstOrNull { it.direction == UsbConstants.USB_DIR_OUT }
            if (entrada == null || saida == null) throw CaboCaiu(UiText(R.string.cable_no_bulk, ingles = "one of the RNDIS bulk endpoints is missing"))

            // openDevice throws if the goggles leave between finding them and opening them.
            val conexao = try {
                usb.openDevice(aparelho)
            } catch (e: RuntimeException) {
                throw CaboCaiu(UiText(R.string.cable_gone_opening, motivo(e), ingles = "the goggles disconnected from USB while opening: ${e.message}"))
            } ?: throw CaboCaiu(UiText(R.string.cable_not_opened, ingles = "Android did not open the goggles on USB"))
            try {
                // The control one first: taken from the system driver, it frees both.
                for (i in listOf(controle, dados)) {
                    val solta = conexao.claimInterface(i, false)
                    if (!solta && !conexao.claimInterface(i, true)) {
                        throw CaboCaiu(UiText(R.string.cable_taken, ingles = "another app is using the goggles: close DJI Fly and similar apps"))
                    }
                    anotar("interface ${i.id} " + if (solta) "free" else "taken from the system driver")
                }
                return UsbCablePipe(usb, aparelho, conexao, controle, dados, saida, entrada)
            } catch (e: CaboCaiu) {
                conexao.close()
                throw e
            }
        }
    }
}
