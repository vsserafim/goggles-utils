package br.eti.serafim.gogglesutils.pcsim

import android.media.MediaCodec
import android.media.MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface
import android.media.MediaCodecInfo.CodecProfileLevel
import android.media.MediaCodecInfo.EncoderCapabilities
import android.media.MediaFormat
import android.view.Surface
import br.eti.serafim.gogglesutils.Falha
import br.eti.serafim.gogglesutils.R
import br.eti.serafim.gogglesutils.UiText
import java.io.Closeable
import java.io.IOException

/**
 * The H.264 encoder of the device, with the settings of the Windows transmitter: CBR, no B-frames, High profile,
 * limited range and the colors of the [destino], BT.709 for PC Display and BT.601 for PC Sim. Every failure of it comes
 * out as [IOException].
 *
 * PC Display gets an IDR per second, as from Windows, because it may lose a frame. For PC Sim, only the first frame is
 * an IDR, and there it differs from Windows: TCP loses nothing, each connection opens an encoder, and one IDR per
 * second, much larger than the other frames, would hold up the sending. Instead, a part of each frame is refreshed by
 * itself, and the whole image, every second.
 */
class ScreenEncoder(largura: Int, altura: Int, fps: Int, bitsPorSegundo: Int, destino: Destination) : Closeable {
    /** A finished frame and the time it went in with, in microseconds. */
    class Quadro(val bytes: ByteArray, val horaUs: Long)

    private val codec: MediaCodec = MediaCodec.createEncoderByType(MediaFormat.MIMETYPE_VIDEO_AVC)
    private val info = MediaCodec.BufferInfo()
    private val h264 = H264()

    /** Whether the encoder refused the latency and profile settings, and kept its own. */
    private val simples: Boolean

    /** How many IDRs have come out. */
    val idrs: Int get() = h264.idrs

    /** Where the frames are drawn. */
    val entrada: Surface

    init {
        val basico = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, largura, altura).apply {
            setInteger(MediaFormat.KEY_COLOR_FORMAT, COLOR_FormatSurface)
            setInteger(MediaFormat.KEY_BIT_RATE, bitsPorSegundo)
            setInteger(MediaFormat.KEY_FRAME_RATE, fps)
            if (destino == Destination.TINKERGLASS) {
                setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1)
                setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT709)
            } else {
                // One hour, and not -1, which is Android's "never": with it, the emulator's encoder puts one in every
                // 30 frames.
                setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 3600)
                setInteger(MediaFormat.KEY_INTRA_REFRESH_PERIOD, fps)
                setInteger(MediaFormat.KEY_COLOR_STANDARD, MediaFormat.COLOR_STANDARD_BT601_PAL)
            }
            setInteger(MediaFormat.KEY_MAX_B_FRAMES, 0)
            setInteger(MediaFormat.KEY_COLOR_RANGE, MediaFormat.COLOR_RANGE_LIMITED)
            setInteger(MediaFormat.KEY_COLOR_TRANSFER, MediaFormat.COLOR_TRANSFER_SDR_VIDEO)
        }
        val completo = MediaFormat(basico).apply {
            setInteger(MediaFormat.KEY_BITRATE_MODE, EncoderCapabilities.BITRATE_MODE_CBR)
            setInteger(MediaFormat.KEY_PROFILE, CodecProfileLevel.AVCProfileHigh)
            setInteger(MediaFormat.KEY_LEVEL, CodecProfileLevel.AVCLevel42)
            setInteger(MediaFormat.KEY_LATENCY, 1)
            setInteger(MediaFormat.KEY_PRIORITY, 0)
            // Twice what is needed: the encoder works faster, and each frame comes out sooner.
            setInteger(MediaFormat.KEY_OPERATING_RATE, 2 * fps)
        }
        try {
            simples = !configurar(completo)
            if (simples) {
                codec.reset()
                if (!configurar(basico)) throw Falha(UiText(R.string.encoder_refused, fps, ingles = "the device's encoder refused 1080p at $fps fps"))
            }
            entrada = codec.createInputSurface()
            codec.start()
        } catch (e: IllegalStateException) {
            codec.release()
            throw Falha(UiText(R.string.encoder_not_opened, e, ingles = "the encoder did not open: $e"), e)
        } catch (e: IOException) {
            codec.release()
            throw e
        }
    }

    private fun configurar(f: MediaFormat) = try {
        codec.configure(f, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
        true
    } catch (_: IllegalArgumentException) {
        false
    } catch (_: IllegalStateException) {
        false
    }

    /** The next finished frame, waited for up to [prazoUs], or null. */
    fun tirar(prazoUs: Long): Quadro? = try {
        val i = codec.dequeueOutputBuffer(info, prazoUs)
        if (i < 0) {
            null
        } else {
            val b = ByteArray(info.size)
            codec.getOutputBuffer(i)!!.apply { position(info.offset) }.get(b)
            codec.releaseOutputBuffer(i, false)
            h264.arrumar(b)?.let { Quadro(it, info.presentationTimeUs) }
        }
    } catch (e: IllegalStateException) {
        throw Falha(UiText(R.string.encoder_failed, e, ingles = "the encoder failed: $e"), e)
    }

    /** The name of the encoder and its SPS and PPS, which tell the profile, the reference and the color of the video. */
    fun descrever() = "encoder ${codec.name}${if (simples) ", on its own settings" else ""}, " +
        (if (codec.outputFormat.containsKey(MediaFormat.KEY_INTRA_REFRESH_PERIOD)) "with" else "without") + " the gradual refresh; headers " +
        h264.cabecalhos.joinToString("") { "%02x".format(it) }

    override fun close() {
        // An encoder that failed can no longer stop, but it can still be released.
        runCatching { codec.stop() }
        entrada.release()
        codec.release()
    }
}
