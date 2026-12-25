package br.eti.serafim.gogglesutils.liveview

// Integers inside packets: little-endian in the goggles protocol, big-endian in IPv4 and
// UDP. Offsets outside the array throw.

internal fun ByteArray.u8(at: Int): Int = this[at].toInt() and 0xff

internal fun ByteArray.le16(at: Int): Int = u8(at) or (u8(at + 1) shl 8)

internal fun ByteArray.le32(at: Int): Int = le16(at) or (le16(at + 2) shl 16)

internal fun ByteArray.be16(at: Int): Int = (u8(at) shl 8) or u8(at + 1)

internal fun ByteArray.putLe16(at: Int, value: Int) {
    this[at] = value.toByte()
    this[at + 1] = (value shr 8).toByte()
}

internal fun ByteArray.putLe32(at: Int, value: Int) {
    putLe16(at, value)
    putLe16(at + 2, value shr 16)
}

internal fun ByteArray.putBe16(at: Int, value: Int) {
    this[at] = (value shr 8).toByte()
    this[at + 1] = value.toByte()
}

/** The bytes written in hexadecimal; spaces are ignored. */
internal fun hex(text: String): ByteArray =
    text.filterNot { it == ' ' }.chunked(2).map { it.toInt(16).toByte() }.toByteArray()
