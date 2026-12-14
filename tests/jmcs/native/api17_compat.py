"""Create an isolated API 17 compatibility copy of pinned PlayPort protocol sources."""
from pathlib import Path
import re
import hashlib


def copy_protocol(source: Path, target: Path) -> None:
    # GPL-3.0 PlayPort 9a0882dd0ffe48e467b59d58b12d81391df55ade.
    sources = {f.relative_to(source): f.read_bytes() for f in sorted(source.rglob("*.kt"))}
    digest = hashlib.sha256()
    for name, data in sources.items():
        digest.update(name.as_posix().encode() + b"\0" + hashlib.sha256(data).digest())
    if digest.hexdigest() != "553657158b009d1938179c3e42c65fc22d79ba1444cfb12a2b7027b901a82b23":
        raise ValueError("Expected all 60 pinned protocol files")
    target.mkdir()
    for name, data in sources.items():
        path = target / name
        path.parent.mkdir(exist_ok=True, parents=True)
        text = data.decode()
        if name.parts[0] == "airplay":
            # Emulator fixture only. Never expose the test listener externally.
            text = text.replace('InetAddress.getByName("::")', 'InetAddress.getByName("127.0.0.1")')

        text = text.replace(": AutoCloseable", ": java.io.Closeable")
        text = text.replace("java.lang.Long.toUnsignedString(value)", "api17UnsignedLong(value)")
        text = text.replace("Integer.toUnsignedString(value)", "api17UnsignedInt(value)")
        text = text.replace("java.lang.Long::toUnsignedString", "::api17UnsignedLong")
        text = text.replace("Math.floorDiv(ns, 1_000_000_000L)", "api17FloorDiv(ns, 1_000_000_000L)")
        text = text.replace("Math.floorMod(ns, 1_000_000_000L)", "api17FloorMod(ns, 1_000_000_000L)")
        path.write_text(text)

    session = target / "airplay/AirPlaySession.kt"
    text = session.read_text()
    # Lab-only selection at the pinned builder call. Keep its encoder and writer.
    site = "val info = AirPlayInfoPlist.build(config)"
    if text.count(site) != 1:
        raise ValueError("Expected one pinned /info builder")
    text = text.replace(site, """val snapshot = (listener as? org.claritylink.lab.LabInfoOwner)
                    ?.infoConfig(this, config) ?: config
                val info = AirPlayInfoPlist.build(snapshot)""")
    text = re.sub(r"internal fun safeClose\(closeable: Closeable\?\) \{.*?\n\}", """internal fun safeClose(closeable: Any?) {
    try {
        when (closeable) {
            is Closeable -> closeable.close()
            is java.net.Socket -> closeable.close()
            is java.net.ServerSocket -> closeable.close()
            is java.net.DatagramSocket -> closeable.close()
        }
    } catch (_: Exception) {
        // Preserve upstream best-effort resource cleanup.
    }
}""", text, count=1, flags=re.S)
    text += """
fun api17FloorDiv(a: Long, b: Long): Long {
    val q = a / b
    val r = a % b
    return if (r != 0L && ((a xor b) < 0L)) q - 1L else q
}
fun api17FloorMod(a: Long, b: Long): Long = a - api17FloorDiv(a, b) * b
fun api17UnsignedLong(value: Long): String =
    java.math.BigInteger(1, java.nio.ByteBuffer.allocate(8).putLong(value).array()).toString()
fun api17UnsignedInt(value: Int): String =
    java.math.BigInteger(1, java.nio.ByteBuffer.allocate(4).putInt(value).array()).toString()
"""
    session.write_text(text)

    log = target / "platform/Log.kt"
    text = log.read_text().replace("""private fun logger(tag: String): org.slf4j.Logger = loggers.computeIfAbsent(tag) {
        LoggerFactory.getLogger(it)
    }""", """private fun logger(tag: String): org.slf4j.Logger {
        loggers[tag]?.let { return it }
        return synchronized(loggers) {
            loggers[tag] ?: LoggerFactory.getLogger(tag).also { loggers[tag] = it }
        }
    }""")
    log.write_text(text)

    liveness = target / "network/TcpLiveness.kt"
    liveness.write_text("""package com.shilapi.xcertplay.network
import java.net.Socket
/** API 17 exposes SO_KEEPALIVE. Fine-grained TCP timers are platform-specific. */
internal object TcpLiveness {
    fun configure(socket: Socket, diagnostic: (String) -> Unit) {
        socket.keepAlive = true
        diagnostic("TCP keepalive enabled; platform controls probe timing")
    }
}
""")

    location = target / "transport/Iap2LocationClient.kt"
    text = location.read_text().replace(": AutoCloseable", ": java.io.Closeable")
    text = re.sub(r"private val fields = java.time.Instant.ofEpochMilli\(millis\)\s*\.atZone\(java.time.ZoneOffset.UTC\)\s*\n\s*val hour: Int = fields.hour\s*\n\s*val minute: Int = fields.minute\s*\n\s*val second: Int = fields.second\s*\n\s*val day: Int = fields.dayOfMonth\s*\n\s*val month: Int = fields.monthValue\s*\n\s*val year: Int = fields.year", """private val calendar = java.util.Calendar.getInstance(java.util.TimeZone.getTimeZone("UTC"), java.util.Locale.US).apply { timeInMillis = millis }
        val hour: Int = calendar.get(java.util.Calendar.HOUR_OF_DAY)
        val minute: Int = calendar.get(java.util.Calendar.MINUTE)
        val second: Int = calendar.get(java.util.Calendar.SECOND)
        val day: Int = calendar.get(java.util.Calendar.DAY_OF_MONTH)
        val month: Int = calendar.get(java.util.Calendar.MONTH) + 1
        val year: Int = calendar.get(java.util.Calendar.YEAR)""", text)
    location.write_text(text)

    remote = target / "mfi/RemoteMfiAuthenticationClient.kt"
    text = remote.read_text().replace("import java.nio.charset.StandardCharsets", "import java.nio.charset.Charset").replace("import java.util.Base64", "import android.util.Base64")
    text = text.replace("StandardCharsets.UTF_8", 'Charset.forName("UTF-8")')
    text = text.replace("Base64.getEncoder().encodeToString(challenge.copyOf())", "Base64.encodeToString(challenge.copyOf(), Base64.NO_WRAP)")
    text = text.replace("Base64.getDecoder().decode(encoded)", "strictDecode(encoded)")
    remote.write_text(text + """
// Android skips invalid characters. Preserve the basic JDK decoder grammar.
internal fun strictDecode(encoded: String): ByteArray {
    val n = encoded.indexOf('=').let { if (it < 0) encoded.length else it }
    val pad = encoded.length - n
    require(n % 4 != 1 && pad <= 2 && (pad == 0 || encoded.length % 4 == 0))
    for (i in encoded.indices) {
        val c = encoded[i]
        require(if (i >= n) c == '=' else
            c in 'A'..'Z' || c in 'a'..'z' || c in '0'..'9' || c == '+' || c == '/')
    }
    return Base64.decode(encoded, Base64.NO_WRAP)
}
""")
