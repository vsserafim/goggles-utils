package br.eti.serafim.gogglesutils.cable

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

/** The goggles on the USB of this device, for the two ways to talk to them: [UsbCablePipe] and [UsbLinkPipe]. */
object UsbGoggles {
    private const val DJI = 0x2CA3
    private const val OCULOS = 0x0020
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

    /**
     * Waits for the turn on the cable, logs the interfaces of the goggles and opens them for [tomar], which takes the
     * ones it needs. Whoever gets a pipe from it gives the turn back with [largar]; if it fails, that is done here.
     */
    internal fun <T> abrir(
        usb: UsbManager, aparelho: UsbDevice, anotar: (String) -> Unit, tomar: (UsbDeviceConnection, List<UsbInterface>) -> T,
    ): T {
        if (!livre.tryAcquire(ESPERA_VEZ_S, TimeUnit.SECONDS)) throw CaboCaiu(UiText(R.string.cable_busy, ingles = "the other function of this app is still using the cable"))
        var conexao: UsbDeviceConnection? = null
        try {
            val interfaces = List(aparelho.interfaceCount, aparelho::getInterface)
            anotar("goggles on USB, with ${aparelho.configurationCount} configuration(s) and ${interfaces.size} interfaces")
            interfaces.forEach { anotar(descrever(it)) }
            // openDevice throws if the goggles leave between finding them and opening them.
            conexao = try {
                usb.openDevice(aparelho)
            } catch (e: RuntimeException) {
                throw CaboCaiu(UiText(R.string.cable_gone_opening, motivo(e), ingles = "the goggles disconnected from USB while opening: ${e.message}"))
            } ?: throw CaboCaiu(UiText(R.string.cable_not_opened, ingles = "Android did not open the goggles on USB"))
            return tomar(conexao, interfaces)
        } catch (e: Throwable) {
            conexao?.close()
            livre.release()
            throw e
        }
    }

    internal fun largar(conexao: UsbDeviceConnection, vararg interfaces: UsbInterface) {
        // Releasing also gives the interface back to the system driver, if it was the driver's.
        interfaces.forEach(conexao::releaseInterface)
        conexao.close()
        livre.release()
    }
}

/**
 * A few read requests always in the queue: the goggles never wait for the app, and the wait timing out does not
 * cancel the request, as the timeout of bulkTransfer would, losing what was arriving. For a single thread.
 */
internal class UsbReads(
    private val usb: UsbManager, private val aparelho: UsbDevice, private val conexao: UsbDeviceConnection, entrada: UsbEndpoint,
) {
    private val leituras = List(NA_FILA) {
        UsbRequest().apply {
            initialize(conexao, entrada)
            clientData = ByteBuffer.allocateDirect(TAMANHO)
        }
    }
    private var vazias = 0

    init {
        leituras.forEach(::enfileirar)
    }

    private fun enfileirar(r: UsbRequest) {
        val b = r.clientData as ByteBuffer
        b.clear()
        if (!r.queue(b)) throw CaboCaiu(UiText(R.string.cable_queue, ingles = "the USB read could not be queued"))
    }

    /** Reads up to [TAMANHO] bytes of a transfer, and returns how many came, or 0 if nothing arrived in time. */
    fun ler(destino: ByteArray, prazoMs: Int): Int {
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

    fun fechar() = leituras.forEach { it.cancel(); it.close() }

    companion object {
        const val TAMANHO = 16 * 1024
        private const val NA_FILA = 8
        private const val VAZIAS_DEMAIS = 50
    }
}
