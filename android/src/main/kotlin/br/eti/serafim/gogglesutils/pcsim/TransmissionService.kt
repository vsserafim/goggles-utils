package br.eti.serafim.gogglesutils.pcsim

import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.content.res.Configuration
import android.graphics.drawable.Icon
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbManager
import android.media.projection.MediaProjection
import android.media.projection.MediaProjectionManager
import android.net.VpnService
import android.os.Handler
import android.os.Looper
import android.os.ParcelFileDescriptor
import android.os.PowerManager
import android.os.Process
import android.system.ErrnoException
import android.system.Os
import android.system.OsConstants
import android.system.StructPollfd
import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import br.eti.serafim.gogglesutils.cable.CablePipe
import br.eti.serafim.gogglesutils.cable.CaboCaiu
import br.eti.serafim.gogglesutils.cable.NetworkLink
import br.eti.serafim.gogglesutils.cable.UsbCablePipe
import br.eti.serafim.gogglesutils.cable.UsbGoggles
import br.eti.serafim.gogglesutils.cable.UsbLinkPipe
import br.eti.serafim.gogglesutils.motivo
import br.eti.serafim.gogglesutils.semInterrupcao
import br.eti.serafim.gogglesutils.tinkerglass.ClosedOnGoggles
import br.eti.serafim.gogglesutils.tinkerglass.Link
import br.eti.serafim.gogglesutils.tinkerglass.LinkDropped
import br.eti.serafim.gogglesutils.tinkerglass.LinkPipe
import br.eti.serafim.gogglesutils.tinkerglass.PcDisplay
import br.eti.serafim.gogglesutils.tinkerglass.Refused
import java.io.IOException
import java.util.Locale
import kotlin.concurrent.thread

/**
 * Connects this device to the goggles and sends the video, to one of the two [Destination]s.
 *
 * Tinkerglass has a link of its own on USB, and nothing else is needed. PC Sim, on Visor, is only on the network of the
 * goggles, and the VPN is only the way to put `192.168.60.1` here without root: it carries only `192.168.60.2`, only
 * from this app, and the packets go out through [NetworkLink], over the cable, and not to the internet. The VPN stays
 * up between a drop of the cable and its return.
 */
class TransmissionService : VpnService() {
    @Volatile private var ativo = false
    @Volatile private var enlace: NetworkLink? = null
    @Volatile private var caboCaiu = false
    @Volatile private var vpnDePe = false
    private var trabalho: Thread? = null
    private var destino = Destination.TINKERGLASS
    private var abrirDesvio: (() -> CablePipe)? = null
    private var abrirDesvioDoLink: (() -> LinkPipe)? = null
    private var projecao: MediaProjection? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == PARAR) parar() else if (trabalho?.isAlive != true) iniciar(intent)
        return START_NOT_STICKY
    }

    override fun onRevoke() = parar()

    /**
     * The language may change in the middle of the transmission: the screens recreate themselves, and the
     * notification does not.
     */
    override fun onConfigurationChanged(newConfig: Configuration) {
        super.onConfigurationChanged(newConfig)
        if (rodando && projecao != null) getSystemService(NotificationManager::class.java).notify(1, aviso())
    }

    override fun onDestroy() = parar()

    private fun iniciar(intent: Intent?) {
        abrirDesvio = SimulatorRoute.ler(intent)
        abrirDesvioDoLink = SimulatorRoute.link(intent)
        PcSimSettings.ler(this)
        destino = PcSimSettings.destination
        PcSimLog.anotar("transmission on, to ${destino.label}" + if (Touchpad.querido) ", with the touchpad" else "")
        PcSimLog.aviso = null
        Touchpad.comecar()
        projecao = intent?.let(::abrirProjecao)
        ativo = true
        rodando = true
        trabalho = thread(name = "bridge") {
            try {
                trabalhar()
            } catch (e: Exception) {
                PcSimLog.avisar(UiText(R.string.transmission_failed, (e as? Falha)?.texto ?: e, ingles = "The transmission stopped because of an error: $e"))
            } finally {
                ativo = false
                projecao?.stop()
                Touchpad.acabar()
                PcSimLog.transmitindo = false
                PcSimLog.anotar("transmission off")
                rodando = false
                stopSelf()
            }
        }
    }

    private fun parar() {
        ativo = false
        trabalho?.interrupt()
    }

    /** The capture that the user allowed in [PcSimActivity], or null if the request is for the test video. */
    private fun abrirProjecao(pedido: Intent): MediaProjection? {
        @Suppress("DEPRECATION") // the replacement is from Android 13
        val permissao = pedido.getParcelableExtra<Intent>(PERMISSAO_DA_TELA) ?: return null
        // Android only hands the capture to a foreground service, and one of this type.
        startForeground(1, aviso(), ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION)
        val p = getSystemService(MediaProjectionManager::class.java).getMediaProjection(Activity.RESULT_OK, permissao)!!
        p.registerCallback(object : MediaProjection.Callback() {
            override fun onStop() {
                if (ativo) PcSimLog.avisar(UiText(R.string.capture_ended, ingles = "Android ended the screen capture, and the transmission stopped"))
                parar()
            }

            override fun onCapturedContentVisibilityChanged(isVisible: Boolean) {
                PcSimLog.anotar(if (isVisible) "the captured app is in view" else "the captured app left the front")
                Touchpad.aparecer(isVisible)
            }
        }, Handler(Looper.getMainLooper()))
        return p
    }

    private fun aviso(): Notification {
        getSystemService(NotificationManager::class.java)
            .createNotificationChannel(NotificationChannel("tela", getString(R.string.notification_channel), NotificationManager.IMPORTANCE_LOW))
        val parar = PendingIntent.getService(this, 0, Intent(this, TransmissionService::class.java).setAction(PARAR), PendingIntent.FLAG_IMMUTABLE)
        val abrir = PendingIntent.getActivity(this, 0, Intent(this, PcSimActivity::class.java), PendingIntent.FLAG_IMMUTABLE)
        return Notification.Builder(this, "tela").setSmallIcon(android.R.drawable.stat_sys_upload)
            .setContentTitle(getString(R.string.notification_title)).setContentIntent(abrir).setOngoing(true)
            .addAction(Notification.Action.Builder(null as Icon?, getString(R.string.stop), parar).build())
            .build()
    }

    private fun abrirFonte(): FrameSource {
        projecao?.let {
            PcSimLog.anotar("the live screen of the device, $FPS frames per second")
            return LiveScreen(it, FPS, Touchpad.querido, destino)
        }
        val quadros = assets.open("test_video.h264").use { PcSim.cortarQuadros(it.readBytes()) }
        PcSimLog.anotar("test video: ${quadros.size} frames, $FPS per second")
        return VideoGravado(quadros, FPS)
    }

    private fun trabalhar() = abrirFonte().use { fonte ->
        // A screen that turns off ends the capture on recent Android versions; when dimmed, it goes whole to the
        // goggles.
        @Suppress("DEPRECATION") // the replacement belongs to a window, and what is in front is another app
        val tela = getSystemService(PowerManager::class.java).newWakeLock(PowerManager.SCREEN_DIM_WAKE_LOCK, "goggles-utils:screen")
        tela.acquire()
        try {
            if (destino == Destination.TINKERGLASS) comTinkerglass(fonte) else comVpn(fonte)
        } finally {
            tela.release()
        }
    }

    private fun comTinkerglass(fonte: FrameSource) {
        try {
            while (ativo) ligacaoAoTinkerglass(fonte)
        } catch (_: InterruptedException) {
        } catch (e: Refused) {
            PcSimLog.avisar(e.texto)
        } catch (e: ClosedOnGoggles) {
            // Opening it again would be against whoever wears the goggles.
            PcSimLog.avisar(e.texto)
        }
    }

    /** One connection to PC Display, from opening it to its end. It returns to be called again. */
    private fun ligacaoAoTinkerglass(fonte: FrameSource) {
        val cano = try {
            abrirCaboDoLink() ?: return Thread.sleep(ESPERA_CABO_MS)
        } catch (e: IOException) {
            return falhouNoCabo(e)
        }
        var medidas: TransmissionStats? = null
        var fluxo: Fluxo? = null
        try {
            Link(cano, versao()).use { link ->
                PcSimLog.estado = UiText(R.string.state_calling_pcdisplay)
                PcDisplay(link, PcSimLog::anotar).transmit(fonte, FPS, { !ativo }, { m, f -> medidas = m; fluxo = f; aoConectar() }) { s, nosOculos ->
                    aoSegundo(medidas!!, fluxo!!, s, nosOculos)
                }
            }
        } catch (e: IOException) {
            desconectou(medidas, fluxo, e)
            if (e is Refused || e is ClosedOnGoggles) throw e
            when {
                !ativo -> Unit
                e is LinkDropped -> falhou(e.texto)
                e is CaboCaiu -> falhouNoCabo(e)
                else -> falhou(UiText(R.string.tinkerglass_failed, motivo(e), ingles = "Tinkerglass: ${e.message}"))
            }
        }
    }

    private fun versao() = packageManager.getPackageInfo(packageName, 0).versionName.orEmpty()

    /** What was going on is over, because of [e]. */
    private fun desconectou(medidas: TransmissionStats?, fluxo: Fluxo?, e: IOException) {
        if (medidas != null) {
            caiuNs = System.nanoTime()
            PcSimLog.anotar("dropped (${e.message}); " + resumo(medidas, fluxo!!))
        }
        PcSimLog.transmitindo = false
        Touchpad.transmitir(false)
    }

    private fun comVpn(fonte: FrameSource) {
        val tun = Builder().setSession(getString(R.string.vpn_session))
            .addAddress("192.168.60.1", 30).addRoute(NetworkLink.OCULOS, 32)
            .addAllowedApplication(packageName).setMtu(MTU)
            .establish() ?: throw Falha(UiText(R.string.vpn_not_given, ingles = "Android did not provide the VPN"))
        tun.use {
            vpnDePe = true
            val subida = thread(name = "tun to cable") { subir(tun) }
            try {
                while (ativo) ligacao(tun, fonte)
            } catch (_: InterruptedException) {
            } finally {
                ativo = false
                vpnDePe = false
                semInterrupcao { subida.join() } // the interrupt from whoever asked to stop is still pending
            }
        }
    }

    /** One life of the cable: from plugging in to coming out. It returns to be called again. */
    private fun ligacao(tun: ParcelFileDescriptor, fonte: FrameSource) {
        val cabo = try {
            abrirCabo() ?: return Thread.sleep(ESPERA_CABO_MS)
        } catch (e: IOException) {
            return falhouNoCabo(e)
        }
        val e = NetworkLink(cabo, ::anotarDoCabo)
        val transmissor = Transmitter(fonte, FPS)
        var descida: Thread? = null
        var vigia: Thread? = null
        caboCaiu = false
        try {
            PcSimLog.estado = UiText(R.string.state_opening_network)
            e.abrir()
            enlace = e
            descida = thread(name = "cable to tun") { descer(e, tun) }
            vigia = thread(name = "watch") { vigiar(transmissor) }
            while (ativo && !caboCaiu) transmitir(transmissor)
        } catch (x: CaboCaiu) {
            falhouNoCabo(x)
        } finally {
            transmissor.interromper()
            // The end of the TCP connection still has to go out over the cable, behind what is in the queue: without
            // it, the goggles would wait for the old connection.
            if (!caboCaiu) semInterrupcao { Thread.sleep(DESPEDIDA_MS) }
            enlace = null
            caboCaiu = true
            semInterrupcao { descida?.join(); vigia?.join() }
            e.close()
        }
    }

    private fun transmitir(transmissor: Transmitter) {
        var medidas: TransmissionStats? = null
        var fluxo: Fluxo? = null
        try {
            PcSimLog.estado = UiText(R.string.state_calling_pcsim)
            transmissor.transmitir(NetworkLink.OCULOS, PcSim.PORTA, { m, f -> medidas = m; fluxo = f; aoConectar() }) { s ->
                aoSegundo(medidas!!, fluxo!!, s)
            }
        } catch (e: IOException) {
            desconectou(medidas, fluxo, e)
            if (ativo && !caboCaiu) falhou(UiText(R.string.pcsim_failed, motivo(e), ingles = "PC Sim: ${e.message}"))
        }
    }

    private var caiuNs = 0L
    private var minutoAnotado = 0

    private fun aoConectar() {
        val volta = if (caiuNs == 0L) "" else ", %.1f s after the drop".format(Locale.ROOT, (System.nanoTime() - caiuNs) / 1e9)
        minutoAnotado = 0
        ultimaFalha = ""
        doCabo.clear()
        PcSimLog.estado = null
        PcSimLog.segundo = null
        PcSimLog.trecho = null
        PcSimLog.nosOculos = null
        PcSimLog.transmitindo = true
        PcSimLog.anotar("the goggles are ready, transmitting$volta")
        Touchpad.transmitir(true)
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_DISPLAY)
    }

    /** [nosOculos] is what the goggles did with the video, for those that tell. */
    private fun aoSegundo(m: TransmissionStats, f: Fluxo, s: TransmissionStats.Segundo, nosOculos: UiText? = null) {
        val medidas = arrayOf<Any>(s.quadros, s.mbps, s.maiorIntervaloMs, s.maiorQuadro / 1024)
        val segundo = UiText(
            R.string.stats_second, *medidas,
            ingles = "%d fps, %.1f Mb/s, longest gap %.0f ms, largest frame %d KB".format(Locale.ROOT, *medidas),
        ).mais(f.segundo())
        PcSimLog.segundo = segundo
        PcSimLog.trecho = resumo(m)
        PcSimLog.nosOculos = nosOculos
        val completo = segundo.ingles + nosOculos?.let { "; ${it.ingles}" }.orEmpty()
        if (!m.bom(s)) PcSimLog.anotar("bad second at %.0f s: %s".format(Locale.ROOT, m.duracaoS, completo))
        val minuto = m.duracaoS.toInt() / 60
        if (minuto > minutoAnotado) {
            minutoAnotado = minuto
            PcSimLog.anotar(resumo(m, f) + nosOculos?.let { "; ${it.ingles}" }.orEmpty())
        }
    }

    /** This text plus [outro], if there is one, separated by a comma. */
    private fun UiText.mais(outro: UiText?) =
        if (outro == null) this else UiText(R.string.stats_more, this, outro, ingles = "$ingles, ${outro.ingles}")

    /** The one for the diagnostics, with what the source measured in the minute. */
    private fun resumo(m: TransmissionStats, f: Fluxo) = listOf(resumo(m).ingles, f.minuto()).filter(String::isNotEmpty).joinToString()

    private fun resumo(m: TransmissionStats): UiText {
        val pior = if (m.piorSegundo == Int.MAX_VALUE) "--" else m.piorSegundo.toString()
        val medidas = arrayOf<Any>(relogio(m.duracaoS), m.quadros, m.media, pior, relogio(m.bonsSeguidosS), FPS)
        return UiText(
            R.plurals.stats_stretch, *medidas, quantos = m.quadros.toInt(),
            ingles = "%s without dropping, %d frames, average %.2f, worst second %s; %s in a row at %d fps".format(Locale.ROOT, *medidas),
        ).mais(if (m.cumpriu) UiText(R.string.stats_criterion, ingles = "CRITERION MET") else null)
    }

    private fun relogio(segundos: Double) = segundos.toInt().let { "%02d:%02d".format(it / 60, it % 60) }

    private var ultimaFalha = ""

    /** Shows the failure, without repeating in the log the same one from a second ago, and waits before trying again. */
    private fun falhou(texto: UiText) {
        mostrar(texto)
        if (ativo) Thread.sleep(ESPERA_FALHA_MS)
    }

    private fun falhouNoCabo(e: IOException) = falhou(UiText(R.string.cable_failed, motivo(e), ingles = "Cable: ${e.message}"))

    private fun mostrar(texto: UiText) {
        PcSimLog.estado = texto
        if (texto.ingles != ultimaFalha) PcSimLog.anotar(texto.ingles)
        ultimaFalha = texto.ingles
    }

    private val doCabo = HashSet<String>()

    /** What is said about the cable when opening it is the same at each attempt: it goes to the log once per plug-in. */
    private fun anotarDoCabo(texto: String) {
        if (doCabo.add(texto)) PcSimLog.anotar(texto)
    }

    private fun abrirCabo(): CablePipe? {
        abrirDesvio?.let { return it() }
        return noUsb { usb, aparelho -> UsbCablePipe.abrir(usb, aparelho, ::anotarDoCabo) }
    }

    private fun abrirCaboDoLink(): LinkPipe? {
        abrirDesvioDoLink?.let { return it() }
        return noUsb { usb, aparelho ->
            if (UsbLinkPipe.tem(aparelho)) return@noUsb UsbLinkPipe.abrir(usb, aparelho, ::anotarDoCabo)
            mostrar(UiText(R.string.link_missing, ingles = "The goggles are on USB, without Tinkerglass"))
            null
        }
    }

    /** Hands the goggles to [abrir], if they are on USB and Android has already allowed it; if not, says what is missing. */
    private fun <T> noUsb(abrir: (UsbManager, UsbDevice) -> T?): T? {
        val usb = getSystemService(UsbManager::class.java)
        val aparelho = UsbGoggles.achar(usb)
        if (aparelho == null) {
            vistoNs = 0
            doCabo.clear()
            mostrar(UsbGoggles.porQueNaoAchou(usb))
            return null
        }
        if (usb.hasPermission(aparelho)) return abrir(usb, aparelho)
        PcSimLog.estado = UiText(R.string.state_usb_permission)
        pedirPermissao(usb, aparelho)
        return null
    }

    private var vistoNs = 0L
    private var pedidoA = ""

    /** Asks once per plug-in, and only if Android's own request, which opens the app, does not come first. */
    private fun pedirPermissao(usb: UsbManager, aparelho: UsbDevice) {
        if (vistoNs == 0L) vistoNs = System.nanoTime()
        if (pedidoA == aparelho.deviceName || System.nanoTime() - vistoNs < ESPERA_PERMISSAO_NS) return
        pedidoA = aparelho.deviceName
        val aviso = Intent("br.eti.serafim.gogglesutils.USB_DO_PCSIM").setPackage(packageName)
        usb.requestPermission(aparelho, PendingIntent.getBroadcast(this, 0, aviso, PendingIntent.FLAG_MUTABLE))
    }

    private fun vigiar(transmissor: Transmitter) {
        while (ativo && !caboCaiu) {
            Thread.sleep(250)
            if (transmissor.travou()) {
                PcSimLog.anotar("the goggles stopped receiving")
                transmissor.interromper()
            }
        }
        transmissor.interromper()
    }

    private fun descer(e: NetworkLink, tun: ParcelFileDescriptor) {
        try {
            while (!caboCaiu) e.receber { b, de, n ->
                // A packet that Android refuses is lost, as on the network.
                try {
                    Os.write(tun.fileDescriptor, b, de, n)
                } catch (_: ErrnoException) {
                }
            }
        } catch (x: CaboCaiu) {
            cair(x)
        }
    }

    private fun subir(tun: ParcelFileDescriptor) {
        Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_DISPLAY)
        val b = ByteArray(NetworkLink.LUGAR_DO_IP + MTU + 1)
        val espera = arrayOf(StructPollfd().apply { fd = tun.fileDescriptor; events = OsConstants.POLLIN.toShort() })
        while (vpnDePe) {
            if (Os.poll(espera, 250) == 0) continue
            val n = try {
                Os.read(tun.fileDescriptor, b, NetworkLink.LUGAR_DO_IP, MTU)
            } catch (e: ErrnoException) {
                if (e.errno == OsConstants.EAGAIN) continue
                PcSimLog.anotar("the VPN dropped: ${e.message}")
                return parar()
            }
            // Without a cable, the packet is lost, and TCP repeats it or gives up.
            try {
                enlace?.mandarIp(b, n)
            } catch (x: CaboCaiu) {
                cair(x)
            }
        }
    }

    private fun cair(x: CaboCaiu) {
        if (!caboCaiu) PcSimLog.anotar("cable: ${x.message}")
        caboCaiu = true
        enlace = null
    }

    companion object {
        private const val PARAR = "parar"
        const val PERMISSAO_DA_TELA = "permissao_da_tela"
        private const val FPS = 60
        private const val MTU = 1500
        private const val ESPERA_CABO_MS = 500L
        private const val DESPEDIDA_MS = 500L
        private const val ESPERA_FALHA_MS = 1_000L
        private const val ESPERA_PERMISSAO_NS = 3_000_000_000L

        /**
         * Whether the transmission is on, even while waiting for the cable. When it is off, the cable is already
         * free.
         */
        @Volatile var rodando = false
            private set

        fun parar(c: Context) {
            if (rodando) c.startService(Intent(c, TransmissionService::class.java).setAction(PARAR))
        }
    }
}
