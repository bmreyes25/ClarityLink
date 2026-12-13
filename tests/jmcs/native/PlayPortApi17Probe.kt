// Offline compatibility probe. Only fixed local fixtures enter the public codecs.
package org.claritylink.lab

import com.shilapi.xcertplay.airplay.BplistCodec
import com.shilapi.xcertplay.airplay.RtspMessage
import java.io.File

@Synchronized
private external fun produce(reject: Boolean, stats: IntArray): Map<String, Any>?

fun main(args: Array<String>) {
    System.load(args[2])
    val stats = IntArray(4)
    var accepted = 0
    var rejected = 0
    var peakSlots = 0
    fun runFixture(reject: Boolean): Map<String, Any>? {
        val result = produce(reject, stats)
        check((result == null) == reject)
        if (result == null) rejected++ else accepted++
        peakSlots = maxOf(peakSlots, stats[3])
        return result
    }
    val original = checkNotNull(runFixture(false))
    val encoded = BplistCodec.encode(original)
    repeat(32) {
        runFixture(true)
        val next = checkNotNull(runFixture(false))
        check(next !== original && next == original)
    }
    check(encoded.contentEquals(BplistCodec.encode(original)))
    check(BplistCodec.decode(encoded) == original)
    exercise(encoded)
    File(args[3]).writeBytes(encoded)
    println("""{"fixture":"arm","accepted":$accepted,"rejected":$rejected,"peakPoolSlots":$peakSlots,"lastCallbacks":${stats[0]},"liveAfter":${stats[1]},"ownershipErrors":${stats[2]}}""")

    val body = File(args[0]).readBytes()
    val info = BplistCodec.decode(body) as Map<*, *>
    check(info["name"] == "unchanged" && (info["displays"] as List<*>).size == 2)
    File(args[1]).writeBytes(BplistCodec.encode(info))
    exercise(body)
}

private fun exercise(body: ByteArray) {
    val requests = ("OPTIONS * RTSP/1.0\r\nCSeq: 16\r\n\r\n" +
        "GET /info RTSP/1.0\r\nCSeq: 17\r\n\r\n").toByteArray(Charsets.US_ASCII)
    val parsed = RtspMessage.parseMessages(requests)
    check(parsed.rest.isEmpty() && parsed.messages.size == 2)
    val (first, second) = parsed.messages
    check(first.method == "OPTIONS" && second.method == "GET" && second.path == "/info")
    val prefix = RtspMessage.buildResponse(first, RtspMessage.Response())
    val wire = prefix + RtspMessage.buildResponse(second, RtspMessage.Response(body = body))
    // A complete first reply never establishes receipt of the second.
    for (split in prefix.size until wire.size) {
        val partial = RtspMessage.parseMessages(wire.copyOf(split))
        val only = partial.messages.single()
        check(only.headers["cseq"] == "16" && only.body.isEmpty())
        val complete = RtspMessage.parseMessages(partial.rest + wire.copyOfRange(split, wire.size))
        val reply = complete.messages.single()
        check(complete.rest.isEmpty() && reply.headers["cseq"] == "17")
        check(reply.method == "RTSP/1.0" && reply.path == "200")
        check(reply.headers["content-length"] == body.size.toString() && reply.body.contentEquals(body))
    }
    println("API17_FRAMING_PASS bytes=${body.size} splits=${wire.size - prefix.size}")
}
