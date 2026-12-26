package br.eti.serafim.gogglesutils.pcsim

import android.content.Context
import br.eti.serafim.gogglesutils.R

/** Where the video goes: the mod that is on the goggles, with the app that receives the video there. */
enum class Destination(val label: String) {
    /** Over the USB link of Tinkerglass. */
    TINKERGLASS("Tinkerglass (PC Display)"),

    /** Over the network of the goggles. */
    VISOR("Visor (PC Sim)"),
}

/** What the user chooses in the settings, kept from one time to the next and in effect right away. */
object PcSimSettings {
    /** [nome] is the resource of its name. */
    class Cor(val nome: Int, val rgb: Int)

    /** The same ones that the Windows transmitter gives to the measurements. */
    val CORES = listOf(
        Cor(R.string.color_white, 0xffffff), Cor(R.string.color_yellow, 0xffff00), Cor(R.string.color_green, 0x00ff00),
        Cor(R.string.color_cyan, 0x00ffff), Cor(R.string.color_orange, 0xff9900), Cor(R.string.color_magenta, 0xff00ff),
        Cor(R.string.color_red, 0xff3333),
    )

    /** The color of the touchpad cursor, in 0xRRGGBB. */
    @Volatile var corDoCursor = CORES.first().rgb
        private set

    @Volatile var destination = Destination.TINKERGLASS
        private set

    fun ler(c: Context) {
        corDoCursor = guardados(c).getInt(COR_DO_CURSOR, corDoCursor)
        val kept = guardados(c).getString(DESTINATION, null)
        destination = Destination.entries.firstOrNull { it.name == kept } ?: Destination.TINKERGLASS
    }

    fun choose(c: Context, d: Destination) {
        destination = d
        guardados(c).edit().putString(DESTINATION, d.name).apply()
    }

    fun escolherCorDoCursor(c: Context, rgb: Int) {
        corDoCursor = rgb
        guardados(c).edit().putInt(COR_DO_CURSOR, rgb).apply()
    }

    private fun guardados(c: Context) = c.getSharedPreferences("ajustes", Context.MODE_PRIVATE)

    private const val COR_DO_CURSOR = "cor_do_cursor"
    private const val DESTINATION = "destination"
}
