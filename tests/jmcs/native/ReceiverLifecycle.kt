package org.claritylink.lab

import com.shilapi.xcertplay.airplay.*
import java.io.File
import java.net.*
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

private external fun beginDisplay(gen: Long, width: Int, height: Int, duplicate: Boolean): Int
private external fun addDisplay(gen: Long, w: Int, h: Int, mmw: Int, mmh: Int,
                                fps: Int, fail: Boolean): Int
private external fun checkDisplay(gen: Long, width: Int, height: Int, w: Int, h: Int): Boolean
private external fun withdrawDisplay(gen: Long): Int
private external fun endDisplay(gen: Long): Boolean
private external fun fdClass(fd: Int): Int

private fun categories() = File("/proc/self/fd").list()!!.map { fdClass(it.toInt()) }
    .filter { it >= 0 }.groupingBy { it }.eachCount()

private val local = InetAddress.getByName("127.0.0.1")
private fun now() = System.nanoTime() / 1000000L
private fun fds() = checkNotNull(File("/proc/self/fd").list()).size
private fun running() = Thread.getAllStackTraces().keys.filter {
    it.isAlive && it.name in listOf("airplay-control", "airplay-screen", "airplay-ntp-rx")
}

private fun sample(label: String) {
    val vm = Runtime.getRuntime()
    val stat = File("/proc/self/stat").readText().substringAfterLast(") ").split(" ")
    val rss = File("/proc/self/status").readLines().first { it.startsWith("VmRSS:") }
        .substringAfter(':').trim().substringBefore(' ')
    println("CL80 $label ms=${now()} ticks=${stat[11].toLong()+stat[12].toLong()} " +
        "heap=${vm.totalMemory()-vm.freeMemory()} rssKiB=$rss threads=${stat[17]} fd=${fds()}")
}

private enum class Fault { NONE, INVALID, BUSY, CANCEL, WORKER, RELEASE, DUPLICATE, GEOMETRY, ALLOCATION }
private val secondaryFaults = listOf(Fault.DUPLICATE, Fault.GEOMETRY, Fault.ALLOCATION)
private class Stop(val fault: Fault) : Exception(fault.name)

// Single caller owns startup and shutdown. Only notification counters cross threads.
private class Owner(val identity: AirPlayIdentity, val fault: Fault) : AirPlaySessionListener {
    private val cleanup = ArrayList<() -> Unit>()
    private val ended = CountDownLatch(1)
    private val ends = AtomicInteger()
    private val active = AtomicInteger()
    private var stopped = false
    private var tcp = 0
    private var udp = 0
    private var session: AirPlaySession? = null
    private var peer: Socket? = null

    override fun onSessionEnded(session: AirPlaySession) {
        ends.incrementAndGet()
        ended.countDown()
    }
    override fun onSessionActive(session: AirPlaySession) { active.incrementAndGet() }

    fun start(seq: Int): Boolean {
        check(!stopped && cleanup.isEmpty())
        val gen = (1L shl 32) + seq
        val secondary = if (seq == 1) null else AirPlayDisplayConfig(
            if (fault == Fault.GEOMETRY) 0 else 640, 400, 100, 60, 30)
        val main = AirPlayDisplayConfig(if (fault == Fault.INVALID) 0 else 800, 480)
        require(main.widthPixels > 0)
        check(beginDisplay(gen, main.widthPixels, main.heightPixels, fault == Fault.DUPLICATE) == 0)
        cleanup.add { check(endDisplay(gen)) }
        fun verify(display: AirPlayDisplayConfig?) {
            check(checkDisplay(gen, main.widthPixels, main.heightPixels,
                display?.widthPixels ?: 0, display?.heightPixels ?: 0))
        }
        verify(null)
        fun register(it: AirPlayDisplayConfig): AirPlayDisplayConfig? {
            val result = addDisplay(gen, it.widthPixels, it.heightPixels,
                it.widthPhysicalMm!!, it.heightPhysicalMm!!, it.fps, fault == Fault.ALLOCATION)
            val expected = when (fault) {
                Fault.DUPLICATE -> 6
                Fault.GEOMETRY -> 5
                Fault.ALLOCATION -> 1
                else -> 0
            }
            check(result == expected) { "display=$result expected=$expected" }
            if (result != 0) {
                verify(null)
                return null
            }
            cleanup.add {
                check(withdrawDisplay(gen) == 0)
                verify(null)
            }
            check(withdrawDisplay(gen - 1) == 2)
            verify(it)
            return it
        }
        // Only successfully registered displays enter the immutable session config.
        val config = AirPlayConfig("lab", "test", "test", "test", main, secondary?.let(::register))
        check((config.cluster == null) == (secondary == null || fault in secondaryFaults))
        val media = CarPlayMediaEngine(object : MediaSink {})
        val timing = NtpClock()
        cleanup.add { timing.close() }
        udp = timing.listen()
        if (fault == Fault.CANCEL) {
            close()
            throw Stop(fault)
        }
        val screen = ScreenStream(ByteArray(32))
        cleanup.add { screen.close() }
        tcp = screen.listen(object : ScreenStream.Listener {})
        val server = ServerSocket()
        cleanup.add { server.close() }
        server.bind(InetSocketAddress(local, if (fault == Fault.BUSY) tcp else 0))
        server.soTimeout = 5000
        val client = Socket()
        cleanup.add { client.close() }
        client.soTimeout = 5000
        client.connect(server.localSocketAddress, 5000)
        peer = client
        val accepted = server.accept()
        cleanup.add { accepted.close() }
        val owner = AirPlaySession(accepted, config, identity, PairingStore(), null, this, media)
        session = owner
        cleanup.add { owner.close() }
        // Fail at the owner-controlled launch boundary before creating the worker.
        if (fault == Fault.WORKER) throw Stop(fault)
        owner.start()
        val reader = client.getInputStream().bufferedReader(Charsets.US_ASCII)
        var cseq = seq * 10
        fun probe(display: AirPlayDisplayConfig?) {
            val request = "OPTIONS * RTSP/1.0\r\nCSeq: ${++cseq}\r\n\r\n"
            client.getOutputStream().write(request.toByteArray(Charsets.US_ASCII))
            check(reader.readLine().startsWith("RTSP/1.0 200 "))
            var matched = false
            while (true) {
                val line = checkNotNull(reader.readLine())
                if (line.isEmpty()) break
                if (line.equals("CSeq: $cseq", true)) matched = true
            }
            check(matched && running().size == 3 && ends.get() == 0 && active.get() == 0)
            verify(display)
        }
        probe(config.cluster)
        if (secondary != null) {
            val workers = running().toSet()
            if (config.cluster == null) {
                // Repeat the rejected registration between replies on the same connection.
                check(register(secondary) == null)
            } else {
                // Native lab withdrawal only. PlayPort's immutable config cannot change here.
                check(withdrawDisplay(gen) == 0)
            }
            probe(null)
            check(withdrawDisplay(gen - 1) == 2)
            check(withdrawDisplay(gen) == 0)
            probe(null)
            check(running().toSet() == workers)
        }
        if (fault == Fault.RELEASE) cleanup.add { throw Stop(fault) }
        return config.cluster != null
    }

    fun disconnect() {
        checkNotNull(peer).close()
        check(ended.await(5, TimeUnit.SECONDS))
    }

    fun close() {
        if (stopped) return
        stopped = true
        val failures = ArrayList<Throwable>()
        for (release in cleanup.asReversed()) {
            try { release() } catch (t: Throwable) { failures.add(t) }
        }
        cleanup.clear()
        for (worker in running()) worker.join(3000)
        check(running().isEmpty() && active.get() == 0)
        check(ends.get() == if (session == null) 0 else 1)
        if (tcp > 0) ServerSocket(tcp, 1, local).close()
        if (udp > 0) DatagramSocket(udp, local).close()
        if (failures.isNotEmpty()) throw failures.single()
    }
}

fun main(args: Array<String>) {
    System.load(args.single())
    println("CL80 before=" + categories())
    sample("baseline")
    val identity = AirPlayIdentity.generate()
    sample("identity")
    println("CL80 identity=" + categories())
    var seq = 0
    var baseline = 0
    var withdrawn = 0
    var degraded = 0
    var startup = 0L
    var shutdown = 0L
    fun cycle(fault: Fault, index: Int) {
        val owner = Owner(identity, fault)
        val begin = now()
        var observed = Fault.NONE
        try {
            try {
                val hadSecondary = owner.start(++seq)
                if (index > 0) {
                    startup += now() - begin
                    if (hadSecondary) withdrawn++ else degraded++
                }
                if (index == 0) {
                    sample("ready")
                    check(runCatching { owner.start(seq) }.exceptionOrNull() is IllegalStateException)
                    Thread.sleep(5000)
                    sample("idle")
                }
            } finally {
                val stop = now()
                try {
                    if (index >= 0 && index % 4 < 2) owner.disconnect()
                } finally {
                    owner.close()
                }
                owner.close()
                if (index > 0) shutdown += now() - stop
            }
        } catch (error: Exception) {
            observed = when (error) {
                is Stop -> error.fault
                is BindException -> Fault.BUSY
                is IllegalArgumentException -> Fault.INVALID
                else -> throw error
            }
        }
        check(observed == if (fault in secondaryFaults) Fault.NONE else fault) { "expected=$fault observed=$observed" }
        if (index == 0) baseline = fds()
        check(fds() == baseline) { "cycle=$seq fd=${fds()} baseline=$baseline" }
        if (index >= 0 && index % 10 == 0) sample("cycle=$index")
    }
    cycle(Fault.NONE, 0)
    for (fault in Fault.values().drop(1)) {
        cycle(fault, -1)
        cycle(Fault.NONE, -1)
        println("CL80 recovered=$fault")
    }
    // Pair rejected starts with valid restarts, varying which peer closes first.
    for (i in 1..50) {
        cycle(if (i % 2 == 1) secondaryFaults[(i / 2) % secondaryFaults.size] else Fault.NONE, i)
    }
    println("CL80_PASS cycles=50 degraded=$degraded withdrawn=$withdrawn recovered=8 categories=${categories()} startAndProbeMs=$startup shutdownMs=$shutdown fd=$baseline")
}
