package br.eti.serafim.gogglesutils

import android.app.Activity
import android.app.Application
import android.content.ClipData
import android.content.Intent
import android.os.Build
import br.eti.serafim.gogglesutils.pcsim.PcSimLog

/** What lasts longer than one screen: the diagnostics, the same for both functions, and the watch for failures. */
class GogglesApp : Application() {
    lateinit var log: DiagnosticLog
        private set
    private var falha = false

    override fun onCreate() {
        super.onCreate()
        FailureReport.watch(this)
        log = DiagnosticLog(this)
        val versao = packageManager.getPackageInfo(packageName, 0).versionName
        log.line("Goggles Utils $versao, ${Build.MANUFACTURER} ${Build.MODEL}, Android ${Build.VERSION.RELEASE}, kernel ${System.getProperty("os.version")}.")
        FailureReport.take(this)?.let {
            log.line("The app closed on a failure:\n$it")
            falha = true
        }
        PcSimLog.ligar(log::line)
    }

    /**
     * Whether the app closed because of a failure last time. Only the first screen that asks gets to know, and tells
     * the user.
     */
    fun falhaPorContar(): Boolean = falha.also { falha = false }
}

internal val Activity.aplicativo get() = application as GogglesApp

/** Saves the diagnostics to Download and opens Android's share sheet. [semArquivo] is for when that is not possible. */
internal fun Activity.compartilharDiagnostico(semArquivo: () -> Unit) = aplicativo.log.export { arquivo ->
    runOnUiThread {
        if (arquivo == null) return@runOnUiThread semArquivo()
        val envio = Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_STREAM, arquivo)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        envio.clipData = ClipData.newRawUri(null, arquivo)
        startActivity(Intent.createChooser(envio, getString(R.string.share)))
    }
}
