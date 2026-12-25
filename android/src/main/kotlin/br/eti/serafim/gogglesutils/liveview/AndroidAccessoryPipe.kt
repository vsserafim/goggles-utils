package br.eti.serafim.gogglesutils.liveview

import android.hardware.usb.UsbAccessory
import android.hardware.usb.UsbManager
import android.os.ParcelFileDescriptor
import android.system.ErrnoException
import android.system.Os
import android.system.OsConstants
import java.io.IOException
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

/**
 * The goggles that took the phone as their accessory. Android's driver has no timeout for
 * reading or writing, so each direction has a thread that may stay blocked in it.
 */
class AndroidAccessoryPipe private constructor(private val descriptor: ParcelFileDescriptor) : AccessoryPipe {
    private val received = ArrayBlockingQueue<ByteArray>(512)
    private val outgoing = LinkedBlockingQueue<ByteArray>()
    @Volatile private var failure: String? = null
    @Volatile private var closed = false
    private val reader = thread(name = "accessory-read", isDaemon = true) { receive() }
    private val writer = thread(name = "accessory-write", isDaemon = true) { transmit() }

    override fun write(bytes: ByteArray) { outgoing.add(bytes) }

    override fun read(timeoutMs: Int): ByteArray? {
        val transfer = received.poll(timeoutMs.toLong(), TimeUnit.MILLISECONDS)
        if (transfer == null) failure?.let { throw IOException(it) }
        return transfer
    }

    override fun close() {
        closed = true
        writer.interrupt()
        // The accessory only opens again after the last read returns, and the goggles send
        // something every second.
        reader.join(1500)
        try { descriptor.close() } catch (_: IOException) { }
    }

    private fun receive() {
        // Android's driver takes at most 16 KiB, and a smaller buffer would cut a transfer.
        val buffer = ByteArray(16 * 1024)
        var empty = 0
        try {
            while (!closed) {
                // Not FileInputStream, to which an empty transfer is the end of the stream.
                val length = Os.read(descriptor.fileDescriptor, buffer, 0, buffer.size)
                if (length == 0) {
                    if (++empty > MAX_EMPTY) { failure = "The USB of the goggles was closed."; return }
                    if (empty > 10) Thread.sleep(10)
                    continue
                }
                empty = 0
                val transfer = buffer.copyOf(length)
                while (!closed && !received.offer(transfer, 100, TimeUnit.MILLISECONDS)) { /* the session is late */ }
            }
        } catch (error: ErrnoException) {
            failure = "Reading from the USB of the goggles stopped: ${error.message}."
        } catch (error: IOException) {
            // Also how close() ends a read that was still waiting.
            failure = "Reading from the USB of the goggles stopped: ${error.message}."
        }
    }

    private fun transmit() {
        var connected = false
        val deadline = System.nanoTime() + CONNECTION_LIMIT_NS
        try {
            while (!closed) {
                val bytes = outgoing.take()
                var sent = 0
                while (sent < bytes.size) sent += try {
                    Os.write(descriptor.fileDescriptor, bytes, sent, bytes.size - sent)
                } catch (error: ErrnoException) {
                    // The goggles did not finish connecting yet, or are not there any more.
                    if (connected || error.errno != OsConstants.ENODEV || System.nanoTime() > deadline) throw error
                    Thread.sleep(100)
                    0
                }
                connected = true
            }
        } catch (error: ErrnoException) {
            failure = "Writing to the USB of the goggles stopped: ${error.message}."
        } catch (_: InterruptedException) {
            // Closing.
        } catch (error: IOException) {
            failure = "Writing to the USB of the goggles stopped: ${error.message}."
        }
    }

    companion object {
        private const val MAX_EMPTY = 200
        private const val CONNECTION_LIMIT_NS = 5_000_000_000L

        fun findGoggles(manager: UsbManager): UsbAccessory? =
            manager.accessoryList?.firstOrNull { it.manufacturer == "DJI" && it.model == "com.dji.logiclink" }

        fun open(manager: UsbManager, log: (String) -> Unit): AccessoryPipe {
            val goggles = findGoggles(manager) ?: throw IOException("The goggles disconnected from USB.")
            log("The goggles command the USB, and Android is their accessory: ${goggles.description}, version ${goggles.version}.")
            val descriptor = try {
                manager.openAccessory(goggles)
            } catch (error: SecurityException) {
                throw IOException("Android did not give access to the USB of the goggles.", error)
            } catch (error: IllegalArgumentException) {
                throw IOException("Android did not open the USB of the goggles: ${error.message}", error)
            } ?: throw IOException("Android did not open the USB of the goggles. Another app, such as DJI Fly, may be using it: close it, and plug the cable in again.")
            log("USB of the goggles open.")
            return AndroidAccessoryPipe(descriptor)
        }
    }
}
