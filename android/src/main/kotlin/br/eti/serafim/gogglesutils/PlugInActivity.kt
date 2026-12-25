package br.eti.serafim.gogglesutils

import android.app.Activity
import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.hardware.usb.UsbManager
import android.os.Bundle
import br.eti.serafim.gogglesutils.liveview.ViewerActivity
import br.eti.serafim.gogglesutils.pcsim.TransmissionService
import br.eti.serafim.gogglesutils.pcsim.PcSimActivity

/** The two functions of the app, which do not use the cable at the same time. */
enum class Funcao(val tela: Class<out Activity>) {
    LIVEVIEW(ViewerActivity::class.java),
    PC_SIM(PcSimActivity::class.java);

    /** The screen of this function came up: it is the one that the next plug-in opens. */
    fun lembrar(c: Context) = guardados(c).edit().putString(ULTIMA, name).apply()

    companion object {
        private const val ULTIMA = "ultima_funcao"

        fun ultima(c: Context): Funcao? = guardados(c).getString(ULTIMA, null).let { nome -> entries.firstOrNull { it.name == nome } }

        private fun guardados(c: Context) = c.getSharedPreferences("inicio", Context.MODE_PRIVATE)
    }
}

/**
 * What Android opens when the goggles show up on USB, with nothing on the screen. It is what keeps a reconnection
 * from asking anything: opened this way, the app already gets the USB permission. It lives in a separate task, so
 * that it can leave without bringing the rest of the app in front of whatever was on the screen.
 */
class PlugInActivity : Activity() {
    override fun onCreate(salvo: Bundle?) {
        super.onCreate(salvo)
        finish()
        val como = if (intent.action == UsbManager.ACTION_USB_ACCESSORY_ATTACHED) "as the USB host" else "on USB"
        // TransmissionService finds the goggles by itself, and the permission request that is on the screen must not
        // vanish.
        if (TransmissionService.rodando || PcSimActivity.pedindo) return aplicativo.log.line("The goggles showed up $como, with PCSim VTX running.")
        val tela = Funcao.ultima(this)?.tela ?: HomeActivity::class.java
        aplicativo.log.line("The goggles showed up $como: opening ${tela.simpleName}.")
        // With LiveView already on the screen, this is how it learns that the permission came.
        val abrir = Intent(this, tela).setAction(intent.action).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        // Opened from scratch, with the home screen underneath: Back leads to the other function, and not out of the
        // app.
        if (tela == HomeActivity::class.java || aberto()) startActivity(abrir)
        else startActivities(arrayOf(Intent(this, HomeActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK), abrir))
    }

    private fun aberto() = getSystemService(ActivityManager::class.java).appTasks.any {
        it.taskInfo.numActivities > 0 && it.taskInfo.baseActivity?.className != PlugInActivity::class.java.name
    }
}
