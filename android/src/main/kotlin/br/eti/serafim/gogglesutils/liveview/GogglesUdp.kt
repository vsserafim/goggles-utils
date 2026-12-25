package br.eti.serafim.gogglesutils.liveview

import br.eti.serafim.gogglesutils.cable.NetworkLink

/**
 * UDP between this app and the goggles' LiveView port, over the network of the cable. Only
 * their LiveView datagrams come out of receive.
 */
class GogglesUdp(private val link: NetworkLink) {
    fun send(payload: ByteArray) {
        // One byte to spare after the packet, for the USB.
        val buffer = ByteArray(AT + HEADERS + payload.size + 1)
        buffer[AT] = 0x45
        buffer.putBe16(AT + 2, HEADERS + payload.size)
        buffer[AT + 8] = 64
        buffer[AT + 9] = PROTOCOL_UDP
        LOCAL_IP.copyInto(buffer, AT + 12)
        GOGGLES_IP.copyInto(buffer, AT + 16)
        buffer.putBe16(AT + 10, checksum(buffer, AT, 20))
        buffer.putBe16(AT + 20, LOCAL_PORT)
        buffer.putBe16(AT + 22, GOGGLES_PORT)
        // UDP checksum 0: not computed, which IPv4 allows.
        buffer.putBe16(AT + 24, 8 + payload.size)
        payload.copyInto(buffer, AT + HEADERS)
        link.mandarIp(buffer, HEADERS + payload.size)
    }

    /** LiveView datagrams of the next USB transfer; empty when none arrived in time. */
    fun receive(timeoutMs: Int): List<ByteArray> {
        val datagrams = ArrayList<ByteArray>(1)
        link.receber(timeoutMs) { buffer, at, size -> datagram(buffer, at, size)?.let(datagrams::add) }
        return datagrams
    }

    /** What is in the IP packet at [at], which is from the goggles to this side, or null if it is not theirs. */
    private fun datagram(bytes: ByteArray, at: Int, size: Int): ByteArray? {
        if (bytes.u8(at) shr 4 != 4) return null
        val ipHeader = (bytes.u8(at) and 0x0f) * 4
        val udp = at + ipHeader
        if (ipHeader < 20 || size < ipHeader + 8 || bytes[at + 9] != PROTOCOL_UDP) return null
        // More fragments, or an offset: the goggles are not known to fragment.
        if (bytes.be16(at + 6) and 0x3fff != 0) return null
        val length = bytes.be16(udp + 4)
        if (bytes.be16(udp) != GOGGLES_PORT || bytes.be16(udp + 2) != LOCAL_PORT || length < 8 || length > size - ipHeader) return null
        return bytes.copyOfRange(udp + 8, udp + length)
    }

    companion object {
        private const val AT = NetworkLink.LUGAR_DO_IP
        private const val HEADERS = 20 + 8
        private const val LOCAL_PORT = 12346
        private const val GOGGLES_PORT = 9003
        private const val PROTOCOL_UDP: Byte = 17
        private val LOCAL_IP = byteArrayOf(192.toByte(), 168.toByte(), 60, 1)
        private val GOGGLES_IP = byteArrayOf(192.toByte(), 168.toByte(), 60, 2)

        internal fun checksum(bytes: ByteArray, from: Int, length: Int): Int {
            var sum = 0
            for (i in from until from + length step 2) sum += bytes.be16(i)
            while (sum shr 16 != 0) sum = (sum and 0xffff) + (sum shr 16)
            return sum.inv() and 0xffff
        }
    }
}
