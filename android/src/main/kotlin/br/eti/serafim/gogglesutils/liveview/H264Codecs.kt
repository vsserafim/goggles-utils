package br.eti.serafim.gogglesutils.liveview

import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaCodecInfo.CodecProfileLevel
import android.media.MediaCodecList
import android.media.MediaFormat
import android.os.Build
import java.nio.ByteBuffer
import java.util.Collections

/** The H.264 decoders and the encoder of this phone, and what was learned about them while the app is open. */
object H264Codecs {
    private const val TYPE = MediaFormat.MIMETYPE_VIDEO_AVC
    private const val MAX_INPUT = 1 shl 20
    private const val BITS_PER_PIXEL = 0.3

    /** Decoders that showed nothing. */
    val unfit: MutableSet<String> = Collections.synchronizedSet(HashSet())

    /** The last decoder that did show the stream. */
    @Volatile var proven: String? = null

    /** In the order of preference for the screen: hardware made for low latency, other hardware, software. */
    fun decoders(): List<MediaCodecInfo> = MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos.filter {
        !it.isEncoder && !it.isAlias && TYPE in it.supportedTypes && !it.name.endsWith(".secure")
    }.sortedBy { if (it.isSoftwareOnly) 2 else if (hasLowLatency(it)) 0 else 1 }
        .ifEmpty { throw IllegalStateException("This device has no H.264 decoder.") }

    fun hasLowLatency(decoder: MediaCodecInfo) = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R &&
        decoder.getCapabilitiesForType(TYPE).isFeatureSupported(MediaCodecInfo.CodecCapabilities.FEATURE_LowLatency)

    /**
     * The decoder for a recording, which leaves the low-latency one to the screen. Without an
     * IDR not every decoder starts, and then only the one that already did will do.
     */
    fun recordingDecoder(startsWithIdr: Boolean): String {
        if (!startsWithIdr) proven?.let { return it }
        val fit = decoders().let { all -> all.filter { it.name !in unfit }.ifEmpty { all } }
        return fit.minBy { if (it.isSoftwareOnly) 2 else if (hasLowLatency(it)) 1 else 0 }.name
    }

    fun decoderFormat(sps: ByteArray, pps: ByteArray): MediaFormat {
        val size = SequenceParameters.parse(sps)
        return MediaFormat.createVideoFormat(TYPE, size?.width ?: 1920, size?.height ?: 1080).apply {
            setByteBuffer("csd-0", ByteBuffer.wrap(sps))
            setByteBuffer("csd-1", ByteBuffer.wrap(pps))
            setInteger(MediaFormat.KEY_MAX_INPUT_SIZE, MAX_INPUT)
        }
    }

    /** The phone's encoder, with more bits than the goggles use, as what it gets has already lost some detail. */
    fun startEncoder(size: SequenceParameters, picturesPerSecond: Int, configured: (MediaCodec) -> Unit): MediaCodec {
        val encoder = MediaCodec.createEncoderByType(TYPE)
        try {
            val format = MediaFormat.createVideoFormat(TYPE, size.width, size.height)
            format.setInteger(MediaFormat.KEY_COLOR_FORMAT, MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface)
            format.setInteger(MediaFormat.KEY_BIT_RATE, (size.width * size.height * picturesPerSecond * BITS_PER_PIXEL).toInt())
            format.setInteger(MediaFormat.KEY_FRAME_RATE, picturesPerSecond)
            format.setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 1)
            if (encoder.codecInfo.getCapabilitiesForType(TYPE).profileLevels.any {
                    it.profile == CodecProfileLevel.AVCProfileHigh && it.level >= CodecProfileLevel.AVCLevel42 }) {
                format.setInteger(MediaFormat.KEY_PROFILE, CodecProfileLevel.AVCProfileHigh)
                format.setInteger(MediaFormat.KEY_LEVEL, CodecProfileLevel.AVCLevel42)
            }
            encoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
            configured(encoder)
            encoder.start()
            return encoder
        } catch (failure: Exception) {
            encoder.release()
            throw failure
        }
    }
}

/**
 * Gives a picture to a decoder; false when it has no free input buffer yet. One that does
 * not fit is left out, and tooLarge tells.
 */
fun MediaCodec.give(picture: AccessUnit, timeUs: Long, waitUs: Long, tooLarge: () -> Unit): Boolean {
    val index = dequeueInputBuffer(waitUs)
    if (index < 0) return false
    val input = getInputBuffer(index)!!
    val fits = picture.bytes.size <= input.capacity()
    if (fits) input.put(picture.bytes) else tooLarge()
    queueInputBuffer(index, 0, if (fits) picture.bytes.size else 0, timeUs, 0)
    return true
}
