"""Opt-in public PlayPort development build. No downloads or installed receiver.

Supply a local GPL-3.0 PlayPort source checkout at the Campaign 73 pin, a
JVM 21+ classpath, JAVA_HOME and kotlinc. Compile in temporary storage only.
"""
import hashlib
import os
from pathlib import Path
import subprocess
import sys

import pytest


HERE = Path(__file__).resolve().parent
NATIVE = HERE.parents[2] / "src/claritylink-jmcs/native"
# 38 control sources at youcci/playport 9a0882dd0ffe48e467b59d58b12d81391df55ade
CONTROL_SHA256 = "0790a866f8272f2a2eca527335273ea2e1040926c1d4a219bc448e439133d4a4"


def development_sources(root: Path, work: Path) -> list[Path]:
    package = root / "protocol/src/main/java/com/shilapi/xcertplay"
    files = sorted([*(package / "airplay").glob("*.kt"),
                    package / "transport/BlockingDuplexByteStream.kt",
                    package / "network/TcpLiveness.kt", package / "platform/Log.kt",
                    package / "mfi/MfiAuthenticator.kt", package / "media/TouchLatencyProbe.kt"])
    digest = hashlib.sha256()
    for file in files:
        digest.update(file.relative_to(package).as_posix().encode() + b"\0")
        digest.update(hashlib.sha256(file.read_bytes()).digest())
    assert digest.hexdigest() == CONTROL_SHA256, "expected Campaign 73 PlayPort control sources"

    # Two opt-in callbacks in a private source build. The pinned lines below
    # are original line numbers. Preserve stock selection on null and issue
    # receipts only for the request/response pairs in a completed batch.
    session = package / "airplay/AirPlaySession.kt"
    lines = session.read_text().splitlines(keepends=True)
    lines[0] += "\nimport org.claritylink.lab.LabPublication\n"
    lines[301] = ("                val receipts = mutableListOf<Pair<RtspMessage.Request, "
                  "RtspMessage.Response>>()\n") + lines[301]
    lines[331] += ('                    if (listener is LabPublication && request.method == "GET" '
                   '&& request.path == "/info")\n                        receipts.add(request to response)\n')
    lines[338] += ("                if (listener is LabPublication)\n"
                   "                    for ((req, reply) in receipts) listener.infoFlushed(this, req, reply)\n")
    lines[394] = lines[394].replace(
        "body = ", "body = (listener as? LabPublication)?.encodeInfo(this, request, info) ?: ")
    copy = work / session.name
    copy.write_text("// PlayPort GPL-3.0, ClarityLink lab callbacks added 2026-12-12.\n" + "".join(lines))
    return [file if file != session else copy for file in files]


def test_receiver_publication(tmp_path: Path) -> None:
    root = os.environ.get("CL_PLAYPORT_SOURCE")
    if not root or sys.platform != "darwin":
        pytest.skip("optional PlayPort integration needs CL_PLAYPORT_SOURCE and host CoreFoundation")
    cp = os.environ["CL_PLAYPORT_CP"]
    jdk = Path(os.environ["JAVA_HOME"])
    sources = development_sources(Path(root), tmp_path)
    library = tmp_path / "libcl_publication.dylib"
    stock = tmp_path / "stock.jar"
    development = tmp_path / "receiver.jar"
    subprocess.run(["clang", "-Wall", "-Wextra", "-Werror", "-std=c11", "-dynamiclib",
                    "-DCL_PLAYPORT_HOST_JNI", "-I", jdk / "include", "-I", jdk / "include/darwin",
                    "-framework", "CoreFoundation", NATIVE / "info_augmentation.c",
                    NATIVE / "receiver_display_state.c", HERE / "test_info_augmentation.c",
                    "-o", library], check=True, timeout=60)
    original = Path(root) / "protocol/src/main/java/com/shilapi/xcertplay/airplay/AirPlaySession.kt"
    for jar in (stock, development):
        files = [original if jar == stock and f.name == original.name else f for f in sources]
        subprocess.run(["kotlinc", "-jvm-target", "21", "-cp", cp, "-d", jar,
                        *files, HERE / "PlayPortPublicationProbe.kt"], check=True, timeout=120)
    for jar, directory, args, expected in (
        (stock, tmp_path, ["--expect-stock"], "STOCK_PASS loaded=true responses=2 nativeCalls=0"),
        (development, tmp_path / "absent", ["--expect-unavailable"],
         "STOCK_PASS loaded=false responses=2 nativeCalls=0"),
        (development, tmp_path, [],
         "PUBLICATION_PASS nativeBodies=3 primaryAndMetadata=unchanged restored=stock aborted=1"),
    ):
        result = subprocess.run(
            [jdk / "bin/java", "-Xcheck:jni", "--enable-native-access=ALL-UNNAMED",
             f"-Djava.library.path={directory}", f"-Djava.io.tmpdir={tmp_path}",
             "-Dorg.slf4j.simpleLogger.defaultLogLevel=warn", "-cp", f"{jar}{os.pathsep}{cp}",
             "org.claritylink.lab.PlayPortPublicationProbeKt", *args],
            text=True, capture_output=True, timeout=45)
        assert result.returncode == 0 and expected in result.stdout, result.stdout + result.stderr
        assert "Exception in thread" not in result.stderr, result.stderr
        print(result.stdout.strip())


def test_playport_api17_framing(tmp_path, monkeypatch):
    """Run three pinned Kotlin sources on the project ARM guest, without the app."""
    import json
    import plistlib
    import re

    serial = os.environ.get("CL_JMCS_API17_ARM_RUNTIME_SERIAL")
    root = os.environ.get("CL_PLAYPORT_SOURCE")
    if not serial or not root or sys.platform != "darwin":
        pytest.skip("requires pinned PlayPort, host CF and explicit API17 ARM emulator")
    from test_info_augmentation import build_host_response

    studio = Path.home() / "ClarityLinkStudio"
    sdk = studio / "tool-cache/android-sdk"
    state = studio / "android-emulators/legacy-api17/runtime-state.json"
    assert re.fullmatch(r"emulator-[0-9]+", serial)
    assert json.loads(state.read_text())["serial"] == serial

    def adb(*args):
        return subprocess.run([sdk / "platform-tools/adb", "-s", serial, *args],
                              check=True, timeout=90, capture_output=True, text=True).stdout.strip()

    for prop, expected in (("ro.kernel.qemu", "1"), ("ro.build.version.sdk", "17"),
                           ("ro.product.cpu.abi", "armeabi-v7a")):
        assert adb("shell", "getprop", prop) == expected

    body, _ = build_host_response(tmp_path, monkeypatch)
    from test_info_augmentation import ndk_host_tools
    tools = ndk_host_tools(os.environ["ANDROID_NDK_HOME"])
    library = tmp_path / "liblab.so"
    subprocess.run([tools / "clang", "--target=armv7a-linux-androideabi17", "-mthumb",
                    "-mfloat-abi=softfp", "-mfpu=vfpv3-d16", "-Os", "-shared", "-fPIC",
                    "-fvisibility=hidden", "-Wall", "-Wextra", "-Werror", "-Wl,--no-undefined",
                    HERE / "lab_jni.c", NATIVE / "info_augmentation.c",
                    NATIVE / "receiver_display_state.c", "-o", library], check=True)
    package = Path(root) / "protocol/src/main/java/com/shilapi/xcertplay/airplay"
    pins = {
        "RtspMessage.kt": "ff1b6cb148f22f792e03be4e0754f83d1391f850cd635067605703ab737fceaa",
        "BplistCodec.kt": "af2596af810be122c6966179d3891ed5831818a8408955fa09aa037ada748682",
        "Bytes.kt": "528d41d464e27d71ba3095017dbeb1fe421a5490f4f9f3532a3f3f7abc89b3f6",
    }
    sources = []
    for name, digest in pins.items():
        source = package / name
        assert hashlib.sha256(source.read_bytes()).hexdigest() == digest, name
        sources.append(source)
    stdlib = os.environ["CL_KOTLIN_STDLIB"]
    jar = tmp_path / "probe.jar"
    subprocess.run(["kotlinc", "-jvm-target", "1.8", "-cp", stdlib, "-d", jar,
                    *sources, HERE / "PlayPortApi17Probe.kt"], check=True, timeout=120)
    rules = tmp_path / "keep.pro"
    rules.write_text("-keep class org.claritylink.lab.PlayPortApi17ProbeKt { public static void main(java.lang.String[]); native <methods>; }\n")
    subprocess.run(["java", "-cp", sdk / "build-tools/36.1.0/lib/d8.jar",
                    "com.android.tools.r8.R8", "--pg-conf", rules, "--min-api", "17", "--lib",
                    sdk / "platforms/android-17/android.jar", "--lib",
                    os.environ["CL_JETBRAINS_ANNOTATIONS"], "--output", tmp_path,
                    jar, stdlib], check=True, timeout=120)
    print("DEX bytes:", (tmp_path / "classes.dex").stat().st_size)
    remote = f"/data/local/tmp/cl-framing-{os.getpid()}"
    created = adb("shell", "mkdir", remote)
    assert not created, created
    try:
        for path in (tmp_path / "classes.dex", body, library):
            adb("push", str(path), remote + "/" + path.name)
        output = adb("shell", "dalvikvm", "-cp", remote + "/classes.dex",
                     "org.claritylink.lab.PlayPortApi17ProbeKt",
                     remote + "/" + body.name, remote + "/result.plist",
                     remote + "/liblab.so", remote + "/arm.plist")
        print(output)
        assert output.count("API17_FRAMING_PASS") == 2
        arm = tmp_path / "arm.plist"
        adb("pull", remote + "/arm.plist", str(arm))
        primary, secondary = plistlib.loads(arm.read_bytes())["displays"]
        assert primary == {"uuid": "12345678-1234-4234-8234-123456789abc"}
        assert secondary["type"] == 111 and secondary["maxFPS"] == 30
        assert (secondary["widthPhysical"], secondary["heightPhysical"]) == (100, 60)
        assert (secondary["widthPixels"], secondary["heightPixels"]) == (800, 480)
        assert secondary["initialViewArea"] == 0
        assert secondary["viewAreas"] == [{
            "originXPixels": 0, "originYPixels": 0, "widthPixels": 800, "heightPixels": 480,
            "safeArea": {"originXPixels": 80, "originYPixels": 40,
                         "widthPixels": 640, "heightPixels": 400},
        }]
        snapshot = json.loads(next(line for line in output.splitlines() if line.startswith("{")))
        snapshot.update(abi="armeabi-v7a", api=17, dex_bytes=(tmp_path / "classes.dex").stat().st_size,
                        response_bytes=arm.stat().st_size)
        (tmp_path / "lab-state.json").write_text(json.dumps(snapshot, indent=2) + "\n")
        result = tmp_path / "result.plist"
        adb("pull", remote + "/result.plist", str(result))
        assert plistlib.loads(result.read_bytes()) == plistlib.loads(body.read_bytes())
    finally:
        cleanup = adb("shell", "rm", "-r", remote)
        assert not cleanup, cleanup
