// Optional host compatibility test. Use the unmodified public PlayPort protocol
// library externally. No app, accessory signer, paired device or media input.
import com.shilapi.xcertplay.airplay.AirPlayConfig
import com.shilapi.xcertplay.airplay.AirPlayDisplayConfig
import com.shilapi.xcertplay.airplay.AirPlayIdentity
import com.shilapi.xcertplay.airplay.AirPlayMediaHandler
import com.shilapi.xcertplay.airplay.AirPlaySession
import com.shilapi.xcertplay.airplay.AirPlaySessionListener
import com.shilapi.xcertplay.airplay.PairingStore
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.CompletableFuture
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

fun main() {
    val native = ProcessBuilder("build/r7b/host/honda_setup_provider_integration_test",
        "--wait-for-close")
        .redirectError(ProcessBuilder.Redirect.INHERIT).start()
    try {
        val events = native.inputStream.bufferedReader()
        fun expect(line: String) {
            check(CompletableFuture.supplyAsync { events.readLine() }.get(5, TimeUnit.SECONDS) == line)
        }
        fun signal(event: Char) {
            native.outputStream.write(event.code)
            native.outputStream.flush()
        }
        expect("PENDING")
        checkLifecycle(checkPending = {
            signal('?')
            expect("STILL_PENDING")
        }, closePending = { signal('C') })
        check(native.waitFor(5, TimeUnit.SECONDS) && native.exitValue() == 0)
        check(events.readLine() == "REVOKED")
        println("Native pending transaction revoked on receiver close")
    } finally {
        if (native.isAlive) native.destroyForcibly()
    }
}

private fun checkLifecycle(checkPending: () -> Unit, closePending: () -> Unit) {
    val loopback = InetAddress.getLoopbackAddress()
    val flushed = CountDownLatch(1)
    val ended = CountDownLatch(1)
    val otherEnded = CountDownLatch(1)
    val otherClosed = AtomicInteger()
    val flushCount = AtomicInteger()
    val closeCount = AtomicInteger()
    val endCount = AtomicInteger()
    val screenCount = AtomicInteger()
    lateinit var owner: AirPlaySession
    lateinit var other: AirPlaySession
    val observer = object : AirPlayMediaHandler, AirPlaySessionListener {
        override fun onSetupResponseSent(session: AirPlaySession) {
            check(session === owner)
            flushCount.incrementAndGet()
            flushed.countDown()
        }

        override fun onScreen(session: AirPlaySession, type: Int, stream: Map<String, Any?>): Int? {
            screenCount.incrementAndGet()
            return null
        }

        override fun onSessionClosed(session: AirPlaySession) {
            if (session !== owner) {
                check(session === other)
                otherClosed.incrementAndGet()
                return
            }
            check(closeCount.incrementAndGet() == 1)
            closePending()
        }

        override fun onSessionEnded(session: AirPlaySession) {
            if (session !== owner) {
                check(session === other && otherClosed.get() == 1)
                otherEnded.countDown()
                return
            }
            check(session === owner && closeCount.get() == 1)
            endCount.incrementAndGet()
            ended.countDown()
        }
    }
    ServerSocket(0, 1, loopback).use { server ->
        server.soTimeout = 5000
        Socket(loopback, server.localPort).use { peer ->
            peer.soTimeout = 5000
            val config = AirPlayConfig("local", "test", "test", "test", AirPlayDisplayConfig(800, 480))
            val identity = AirPlayIdentity.generate()
            fun accept() = AirPlaySession(server.accept(), config, identity,
                PairingStore(), null, observer, observer)
            owner = accept()
            owner.use {
                owner.start()
                val request = "OPTIONS * RTSP/1.0\r\nCSeq: 1\r\n\r\n"
                peer.getOutputStream().write(request.toByteArray(Charsets.US_ASCII))
                val response = peer.getInputStream().bufferedReader(Charsets.US_ASCII)
                check(response.readLine().startsWith("RTSP/1.0 200 "))
                check(flushed.await(5, TimeUnit.SECONDS))
                // A second connection to the same receiver ends first. It
                // must not revoke the pending transaction for the first.
                Socket(loopback, server.localPort).use { unrelated ->
                    other = accept()
                    other.use {
                        other.start()
                        unrelated.shutdownOutput()
                        check(otherEnded.await(5, TimeUnit.SECONDS))
                    }
                }
                check(otherClosed.get() == 1 && closeCount.get() == 0)
                check(screenCount.get() == 0 && endCount.get() == 0)
                checkPending()
                peer.shutdownOutput()
                check(ended.await(5, TimeUnit.SECONDS))
            }
        }
    }
    println("OPTIONS=1 SETUP=0 flushCallbacks=${flushCount.get()} screens=${screenCount.get()} " +
        "otherClosed=${otherClosed.get()} closed=${closeCount.get()} ended=${endCount.get()}")
    check(closeCount.get() == 1 && endCount.get() == 1)
    // The pinned library signals after a flush, even for OPTIONS alone.
    // This callback must never enable a ClarityLink child.
    check(flushCount.get() >= 1)
}
