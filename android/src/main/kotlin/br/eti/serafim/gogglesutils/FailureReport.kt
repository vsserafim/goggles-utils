package br.eti.serafim.gogglesutils

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * Why the app died, kept for the next time it opens: on a phone without adb nothing else
 * tells. An exception leaves its stack trace; for the rest, there is what Android recorded.
 */
object FailureReport {
    private const val FILE = "falha.txt"

    /** From here on, an exception nobody handles is written down before Android closes the app. */
    fun watch(context: Context) {
        val file = File(context.filesDir, FILE)
        val android = Thread.getDefaultUncaughtExceptionHandler()
        Thread.setDefaultUncaughtExceptionHandler { thread, failure ->
            try { file.appendText("${time(System.currentTimeMillis())}  thread ${thread.name}\n${failure.stackTraceToString()}\n") } catch (_: Exception) { }
            android?.uncaughtException(thread, failure)
        }
    }

    /** The report of the failures since the last call, or null when there were none. */
    fun take(context: Context): String? {
        val file = File(context.filesDir, FILE)
        val trace = if (file.isFile) file.readText().also { file.delete() } else ""
        return (trace + exits(context)).trim().ifEmpty { null }
    }

    private fun exits(context: Context): String {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return ""
        val preferences = context.getSharedPreferences("falhas", Context.MODE_PRIVATE)
        val seen = preferences.getLong("visto", 0)
        val exits = context.getSystemService(ActivityManager::class.java)
            .getHistoricalProcessExitReasons(null, 0, 10).filter { it.timestamp > seen }
        exits.maxOfOrNull { it.timestamp }?.let { preferences.edit().putLong("visto", it).apply() }
        return exits.mapNotNull { exit -> reason(exit)?.let { "${time(exit.timestamp)}  $it: ${exit.description}\n" } }.joinToString("")
    }

    private fun reason(exit: ApplicationExitInfo): String? = when (exit.reason) {
        ApplicationExitInfo.REASON_CRASH -> "Exception"
        ApplicationExitInfo.REASON_CRASH_NATIVE -> "Failure in native code, signal ${exit.status}"
        ApplicationExitInfo.REASON_ANR -> "The app did not respond"
        ApplicationExitInfo.REASON_LOW_MEMORY -> "Out of memory"
        ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> "The app did not start"
        ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE -> "Excessive resource usage"
        else -> null // closed by the user or by Android, in the ordinary way
    }

    private fun time(milliseconds: Long) = SimpleDateFormat("dd/MM HH:mm:ss", Locale.ROOT).format(Date(milliseconds))
}
