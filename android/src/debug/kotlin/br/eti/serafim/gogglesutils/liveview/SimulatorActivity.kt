package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.tinkerglass.TcpLinkPipe
import java.io.File
import java.io.IOException

/**
 * The same screen with simulated goggles, to run the app in the emulator, which has no
 * USB. They send stream.h264 from the app's external files folder, at 50 pictures/s:
 *   adb push stream.h264 /sdcard/Android/data/br.eti.serafim.gogglesutils/files/
 *   adb shell am start -n br.eti.serafim.gogglesutils/.liveview.SimulatorActivity
 * With "--ez accessory true" they command the USB, as with DJI Fly, and send 30 pictures/s.
 * A capture of the real goggles works too, and shows it in the emulator's decoders.
 *
 * With "--es fake_tinkerglass host:port", they are those of testing/fake_tinkerglass.py, with Screen Cast.
 */
class SimulatorActivity : ViewerActivity() {
    override fun cable() = Cable.READY

    override fun hasTinkerglass() = intent.getStringExtra("fake_tinkerglass") != null

    override fun source(viaTinkerglass: Boolean) = VideoSource { log, onConnected, onVideo, stopped ->
        if (viaTinkerglass) {
            val pipe = TcpLinkPipe(intent.getStringExtra("fake_tinkerglass")!!)
            return@VideoSource screenCast(pipe).receive(log, onConnected, onVideo, stopped)
        }
        val units = units(log)
        if (intent.getBooleanExtra("accessory", false))
            SimulatedAccessory(units, unitsPerSecond = 30).use { AccessorySession(it, log, onVideo, onConnected).run(stopped) }
        else LiveSession(SimulatedGoggles(units, unitsPerSecond = intent.getIntExtra("rate", 50)), log, onVideo, onConnected).run(stopped)
    }

    private fun units(log: (String) -> Unit): Sequence<ByteArray> {
        val stream = File(getExternalFilesDir(null), "stream.h264")
        if (!stream.isFile) throw IOException("The file $stream is missing.")
        log("Simulated goggles, with ${stream.length()} bytes of H.264.")
        val pictures = AccessUnitSplitter()
        return sequence {
            stream.inputStream().use { input ->
                val buffer = ByteArray(64 * 1024)
                while (true) {
                    val length = input.read(buffer)
                    if (length < 0) break
                    pictures.append(buffer.copyOf(length)).forEach { yield(it.bytes) }
                }
            }
        }
    }
}
