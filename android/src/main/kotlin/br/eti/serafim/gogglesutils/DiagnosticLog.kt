package br.eti.serafim.gogglesutils

import android.content.ContentValues
import android.content.Context
import android.net.Uri
import android.os.Environment
import android.provider.MediaStore
import android.util.Log
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.Executors

/**
 * What the app did, in its private storage, up to a size. It leaves the phone only when
 * the user shares it, or over adb, as the lines also go to Android's log. They are written
 * on a thread of their own.
 */
class DiagnosticLog(private val context: Context) {
    private val writer = Executors.newSingleThreadExecutor { Thread(it, "log") }
    private val file = File(context.filesDir, "diagnostico.txt")
    private val older = File(context.filesDir, "diagnostico-anterior.txt")

    fun line(text: String) {
        Log.i(TAG, text)
        val time = SimpleDateFormat("dd/MM HH:mm:ss.SSS", Locale.ROOT).format(Date())
        writer.execute {
            try {
                if (file.length() > MAX_SIZE) file.renameTo(older)
                FileOutputStream(file, true).use { it.write("$time  $text\n".toByteArray()) }
            } catch (_: IOException) {
                // There is nowhere else to tell it.
            }
        }
    }

    /** Copies everything to Download/Goggles Utils, off the main thread, and gives the copy. */
    fun export(onDone: (Uri?) -> Unit) = writer.execute(
        Runnable {
            onDone(try { copy() } catch (_: IOException) { null } catch (_: RuntimeException) { null })
        },
    )

    private fun copy(): Uri {
        val name = "diagnostics-" + SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(Date()) + ".txt"
        val uri = context.contentResolver.insert(
            MediaStore.Downloads.EXTERNAL_CONTENT_URI,
            ContentValues().apply {
                put(MediaStore.Downloads.DISPLAY_NAME, name)
                put(MediaStore.Downloads.MIME_TYPE, "text/plain")
                put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS + "/Goggles Utils")
            },
        ) ?: throw IOException("Android did not create the file $name.")
        val output = context.contentResolver.openOutputStream(uri) ?: throw IOException("Android did not open the file $name.")
        output.use { for (part in listOf(older, file)) if (part.isFile) part.inputStream().use { input -> input.copyTo(it) } }
        return uri
    }

    private companion object {
        const val MAX_SIZE = 512L shl 10
        const val TAG = "GogglesUtils"
    }
}
