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
