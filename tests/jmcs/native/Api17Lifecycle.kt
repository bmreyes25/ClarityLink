package org.claritylink.lab

import com.shilapi.xcertplay.airplay.*
import com.shilapi.xcertplay.mfi.strictDecode
import com.shilapi.xcertplay.network.TcpLiveness
import com.shilapi.xcertplay.transport.*
import java.io.File
import java.net.*

private fun workers() = Thread.getAllStackTraces().keys.filter {
    it.isAlive && (it.name == "airplay-screen" || it.name == "airplay-ntp-rx")
}

private fun descriptors() = checkNotNull(File("/proc/self/fd").list()).size

private fun elapsedMs() = System.nanoTime() / 1000000L

private fun cpuTicks(): Long {
    val fields = File("/proc/self/stat").readText().substringAfterLast(") ").split(" ")
    return fields[11].toLong() + fields[12].toLong()
}

fun main() {
    val start = elapsedMs()
    val cpu = cpuTicks()
    check(api17UnsignedLong(-1L) == "18446744073709551615")
    check(api17UnsignedInt(-1) == "4294967295")
    check(api17FloorDiv(-1, 1000000000) == -1L && api17FloorMod(-1, 1000000000) == 999999999L)
    for (name in listOf("airplay.AirPlaySession", "airplay.CarPlayMediaEngine",
                        "iap2.session.Iap2Session", "transport.Iap2LinkChannel",
                        "transport.Iap2CsmChannel", "mfi.RemoteMfiAuthenticationClient")) {
        Class.forName("com.shilapi.xcertplay.$name", false, ScreenStream::class.java.classLoader)
    }
    com.shilapi.xcertplay.platform.Log.i("CL77", "lifecycle probe")
    val location = NmeaLocationEncoder.encode(CarPlayLocationFix(0.0, 0.0, timestampMillis = 951782400000L))
    check("290200" in location && "000000.00" in location)
    for (input in listOf("Zg", "Zg==")) check(strictDecode(input).contentEquals(byteArrayOf(102)))
    for (bad in listOf("Z", "Zg=", "Z g==", "=Zg=", "Zg==!", "Zg===")) {
        try {
            strictDecode(bad)
            error("accepted malformed Base64")
        } catch (_: IllegalArgumentException) {}
    }
    val socket = Socket()
    try {
        TcpLiveness.configure(socket) {}
        check(socket.keepAlive)
    } finally {
        safeClose(socket)
    }
    check(socket.isClosed)
    val loop = InetAddress.getByName("127.0.0.1")
    var baseline = 0
    var first = 0L
    repeat(13) { cycle ->
        val clock = NtpClock()
        val screen = ScreenStream(ByteArray(32))
        val tcp: Int
        val udp: Int
        try {
            udp = clock.listen()
            tcp = screen.listen(object : ScreenStream.Listener {})
            check(tcp > 0 && udp > 0)
            try {
                clock.listen()
                error("duplicate timing listener")
            } catch (_: IllegalStateException) {}
            check(workers().size == 2)
            if (cycle == 0) first = elapsedMs() - start
        } finally {
            screen.close()
            clock.close()
            screen.close()
            clock.close()
        }
        for (worker in workers()) worker.join(3000)
        check(workers().isEmpty())
        ServerSocket(tcp, 1, loop).close()
        DatagramSocket(udp, loop).close()
        if (cycle == 0) baseline = descriptors()
        check(descriptors() == baseline)
    }
    val heap = Runtime.getRuntime()
    println("CL77_PASS cycles=12 workers=0 fd=$baseline firstMs=$first " +
        "elapsedMs=${elapsedMs()-start} cpuTicks=${cpuTicks()-cpu} " +
        "heapBytes=${heap.totalMemory()-heap.freeMemory()}")
}
