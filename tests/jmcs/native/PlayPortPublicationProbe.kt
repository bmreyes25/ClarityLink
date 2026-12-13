// Optional host-only integration with a public source development build.
// See Campaign 73 for the two added callbacks. Neither is a stock JMCS API.
package org.claritylink.lab

import com.shilapi.xcertplay.airplay.*
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.IdentityHashMap
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit

interface LabPublication {
    fun encodeInfo(session: AirPlaySession, request: RtspMessage.Request,
                   info: Map<String, Any?>): ByteArray?
    fun infoFlushed(session: AirPlaySession, request: RtspMessage.Request,
                    response: RtspMessage.Response)
}

private object PublicationProbe {
    fun initialize(): Boolean = try {
        System.loadLibrary("cl_publication")
        true
    } catch (_: UnsatisfiedLinkError) {
        false
    } catch (_: SecurityException) {
        false
    }

    // Serialize the host CF test adapter's allocation counters.
    @Synchronized external fun encode(generation: Long, stock: ByteArray, fps: Int): ByteArray?
}

// Exactly one live owner. No session pointer, peer input, or authentication
// material crosses JNI. The optional fps is explicit lab policy only.
private class Owner(private var loaded: Boolean) : LabPublication, AirPlaySessionListener, AirPlayMediaHandler {
    private var active: AirPlaySession? = null
    private var generation = 0L
    private var labFps: Int? = null
    private val pending = IdentityHashMap<RtspMessage.Request, ByteArray>()
    val written = LinkedBlockingQueue<Pair<String, ByteArray>>()
    val ended = LinkedBlockingQueue<AirPlaySession>()
    @Volatile var stopBeforeWrite = false
    var attempts = 0
        private set
    val aborted = LinkedBlockingQueue<Int>()

    @Synchronized fun bind(session: AirPlaySession) {
        check(active == null && pending.isEmpty())
        generation = Math.incrementExact(generation)
        active = session
    }

    @Synchronized fun configure(session: AirPlaySession, fps: Int?): Boolean {
        if (session !== active || pending.isNotEmpty()) return false
        labFps = fps
        return true
    }

    @Synchronized override fun encodeInfo(session: AirPlaySession, request: RtspMessage.Request,
                                          info: Map<String, Any?>): ByteArray? {
        val fps = labFps ?: return null
        if (!loaded || session !== active || request.method != "GET" || request.path != "/info" ||
            request.headers["cseq"].isNullOrEmpty()) return null
        val list = info["displays"] as? List<*> ?: return null
        val primary = list.singleOrNull() as? Map<*, *> ?: return null
        if (primary["type"] != 110 || primary["uuid"] != AirPlayInfoPlist.MAIN_UUID) return null
        ++attempts
        val bytes = try {
            PublicationProbe.encode(generation, BplistCodec.encode(info), fps)
        } catch (_: UnsatisfiedLinkError) {
            // A loadable library can still lack the encoder entry.
            loaded = false
            null
        } ?: return null
        pending[request] = bytes
        if (stopBeforeWrite) session.close() // Test shutdown after selection, before I/O.
        return if (session === active) bytes else null
    }

    @Synchronized override fun infoFlushed(session: AirPlaySession, request: RtspMessage.Request,
                                          response: RtspMessage.Response) {
        if (session !== active) return
        val expected = pending.remove(request) ?: return
        if ((response.status ?: 200) == 200 && response.body === expected)
            written.add(request.headers.getValue("cseq") to expected)
    }

    @Synchronized override fun onSessionClosed(session: AirPlaySession) {
        if (session === active) {
            if (pending.isNotEmpty()) aborted.add(pending.size)
            pending.clear()
            labFps = null
            active = null
        }
    }

    override fun onSessionEnded(session: AirPlaySession) { ended.add(session) }
}

private fun same(a: Any?, b: Any?): Boolean = when {
    a is ByteArray && b is ByteArray -> a.contentEquals(b)
    a is List<*> && b is List<*> -> a.size == b.size && a.indices.all { same(a[it], b[it]) }
    a is Map<*, *> && b is Map<*, *> -> a.keys == b.keys && a.keys.all { same(a[it], b[it]) }
    else -> a == b
}

private fun verifyBody(stock: ByteArray, body: ByteArray) {
    val original = BplistCodec.decode(stock) as Map<*, *>
    val actual = BplistCodec.decode(body) as Map<*, *>
    check(same(original - "displays", actual - "displays"))
    val displays = actual["displays"] as List<*>
    check(displays.size == 2 && same(original["displays"], displays.take(1)))
    val child = displays.last() as Map<*, *>
    check(child["type"] == 111L && child["maxFPS"] == 24L &&
        child["uuid"] == "abcdefab-cdef-4abc-8def-abcdefabcdef")
}

fun main(args: Array<String>) {
    val loaded = PublicationProbe.initialize()
    val unavailable = args.contentEquals(arrayOf("--expect-unavailable"))
    val stockReceiver = args.contentEquals(arrayOf("--expect-stock"))
    check(loaded == !unavailable)
    val config = AirPlayConfig("local", "lab", "lab", "test", AirPlayDisplayConfig(800, 480))
    val stock = BplistCodec.encode(AirPlayInfoPlist.build(config))
    val owner = Owner(loaded)
    val identity = AirPlayIdentity.generate()
    val loopback = InetAddress.getLoopbackAddress()
    ServerSocket(0, 1, loopback).use { server ->
        server.soTimeout = 5000
        fun connect(bind: Boolean, block: (AirPlaySession, Socket) -> Unit): AirPlaySession {
            Socket(loopback, server.localPort).use { peer ->
                peer.soTimeout = 5000
                val session = AirPlaySession(server.accept(), config, identity,
                    PairingStore(), null, owner, owner)
                session.use {
                    if (bind) owner.bind(session)
                    session.start()
                    block(session, peer)
                    if (!peer.isOutputShutdown) peer.shutdownOutput()
                    check(owner.ended.poll(5, TimeUnit.SECONDS) === session)
                }
                return session
            }
        }

        fun request(peer: Socket, seq: Int, contributed: Boolean = false,
                    options: Boolean = false, pipeline: Boolean = false) {
            val method = if (options) "OPTIONS *" else "GET /info"
            val prefix = if (pipeline) "OPTIONS * RTSP/1.0\r\nCSeq: ${seq - 1}\r\n\r\n" else ""
            val wire = prefix + "$method RTSP/1.0\r\nCSeq: $seq\r\n\r\n"
            peer.getOutputStream().write(wire.toByteArray())
            val input = peer.getInputStream()
            val part = ByteArray(4096)
            var buffer = ByteArray(0)
            val replies = mutableListOf<RtspMessage.Request>()
            val count = if (pipeline) 2 else 1
            while (replies.size < count) {
                val length = input.read(part)
                check(length > 0 && buffer.size < 1024 * 1024)
                val parsed = RtspMessage.parseMessages(buffer + part.copyOf(length))
                replies.addAll(parsed.messages)
                buffer = parsed.rest
            }
            check(buffer.isEmpty() && replies.size == count)
            replies.forEachIndexed { index, reply ->
                check(reply.method == "RTSP/1.0" && reply.path == "200")
                check(reply.headers["cseq"] == (seq - count + index + 1).toString())
                check(reply.headers["content-length"]?.toInt() == reply.body.size)
            }
            if (pipeline) check(replies.first().body.isEmpty())
            val reply = replies.last()
            if (contributed) {
                val receipt = checkNotNull(owner.written.poll(5, TimeUnit.SECONDS)) { "No matching publication for $seq" }
                check(receipt.first == seq.toString() && receipt.second.contentEquals(reply.body))
                verifyBody(stock, reply.body)
            } else if (options) check(reply.body.isEmpty())
            else check(stock.contentEquals(reply.body))
            check(owner.written.isEmpty())
        }

        if (unavailable || stockReceiver) {
            connect(true) { session, peer ->
                check(owner.configure(session, 24))
                request(peer, 1)
                request(peer, 2, options = true)
                request(peer, 3)
            }
            check(owner.attempts == 0)
            println("STOCK_PASS loaded=$loaded responses=2 nativeCalls=0")
            return
        }

        val old = connect(true) { session, peer ->
            request(peer, 1)
            check(owner.configure(session, 121)) // rejected by native policy
            request(peer, 2)
            check(owner.configure(session, 24))
            request(peer, 3, options = true)
            request(peer, 4, contributed = true)
            connect(false) { other, socket ->
                check(!owner.configure(other, 24))
                request(socket, 4)
            }
            request(peer, 6, contributed = true, pipeline = true)
            check(owner.configure(session, null))
            request(peer, 7)
        }
        connect(true) { session, peer ->
            check(owner.aborted.isEmpty() && owner.configure(session, 24))
            owner.stopBeforeWrite = true
            peer.getOutputStream().write("GET /info RTSP/1.0\r\nCSeq: 4\r\n\r\n".toByteArray())
            check(peer.getInputStream().read() == -1)
        }
        check(owner.aborted.poll() == 1 && owner.written.isEmpty())
        owner.stopBeforeWrite = false
        connect(true) { session, peer ->
            check(!owner.configure(old, 24))
            request(peer, 1)
            check(owner.configure(session, 24))
            request(peer, 4, contributed = true)
        }
        check(owner.aborted.isEmpty() && owner.written.isEmpty() && owner.attempts == 5)
        println("PUBLICATION_PASS nativeBodies=3 primaryAndMetadata=unchanged restored=stock aborted=1")
    }
}
