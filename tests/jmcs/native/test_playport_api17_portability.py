"""Opt-in offline build of PlayPort protocol, with no identity or phone input."""
import json
import os
from pathlib import Path
import re
import subprocess
import uuid

import pytest

from api17_compat import copy_protocol


@pytest.fixture(scope="module", params=["--debug", "--release"])
def arm_protocol(request, tmp_path_factory):
    mode = request.param
    tmp_path = tmp_path_factory.mktemp("protocol")
    root = os.getenv("CL_PLAYPORT_FULL_SOURCE")
    serial = os.getenv("CL_JMCS_API17_ARM_RUNTIME_SERIAL")
    if not root or not serial:
        pytest.skip("requires pinned full PlayPort sources and guarded ARM lab")
    studio = Path.home() / "ClarityLinkStudio"
    sdk = studio / "tool-cache/android-sdk"
    state = studio / "android-emulators/legacy-api17/runtime-state.json"
    assert re.fullmatch(r"emulator-[0-9]+", serial)
    assert json.loads(state.read_text())["serial"] == serial

    def adb(*args):
        return subprocess.run([sdk / "platform-tools/adb", "-s", serial, *args],
                              capture_output=True, text=True, timeout=180, check=True).stdout.strip()

    for key, expected in (("ro.kernel.qemu", "1"), ("ro.build.version.sdk", "17"),
                          ("ro.product.cpu.abi", "armeabi-v7a"), ("sys.boot_completed", "1")):
        assert adb("shell", "getprop", key) == expected
    lab = Path(__file__).resolve().parent
    native = lab.parents[2] / "src/claritylink-jmcs/native"
    prebuilt = sdk / "ndk/23.2.8568313/toolchains/llvm/prebuilt"
    clang, = prebuilt.glob("*/bin/armv7a-linux-androideabi17-clang")
    library = tmp_path / "libdisplay.so"
    subprocess.run([clang, "-mfloat-abi=softfp", "-mfpu=vfpv3-d16", "-Os",
                    "-shared", "-fPIC", "-Werror", "-DCL_RECEIVER_JNI",
                    lab / "arm_info_harness.c", native / "receiver_display_state.c",
                    native / "info_augmentation.c", "-o", library], check=True, timeout=60)
    print(mode, "JNI bytes", library.stat().st_size)
    source = tmp_path / "protocol"
    copy_protocol(Path(root) / "protocol/src/main/java/com/shilapi/xcertplay", source)
    android = sdk / "platforms/android-17/android.jar"
    jars = [Path(os.environ[key]) for key in ("CL_KOTLIN_STDLIB", "CL_BCPROV", "CL_SLF4J_API")]
    jar = tmp_path / "lab.jar"
    subprocess.run(["kotlinc", "-no-stdlib", "-no-reflect", "-jvm-target", "1.8", "-no-jdk",
                    "-cp", os.pathsep.join(map(str, [android, *jars])), source,
                    Path(__file__).with_name("Api17Lifecycle.kt"),
                    Path(__file__).with_name("ReceiverLifecycle.kt"), "-d", jar], check=True, timeout=180)
    subprocess.run(["java", "-cp", sdk / "build-tools/36.1.0/lib/d8.jar",
                    "com.android.tools.r8.D8", mode, "--min-api", "17", "--lib", android,
                    "--output", tmp_path, jar, *jars], check=True, timeout=180)
    dex = tmp_path / "classes.dex"
    assert list(tmp_path.glob("*.dex")) == [dex]
    print(mode, "DEX bytes", dex.stat().st_size)
    remote = "/data/local/tmp/cl81-" + uuid.uuid4().hex + ".dex"
    so = remote + ".so"
    try:
        adb("push", library, so)
        adb("push", dex, remote)
        yield adb, remote, so
    finally:
        assert not adb("shell", "rm", "-f", remote, so)


def test_api17_publication(arm_protocol):
    adb, remote, so = arm_protocol
    entry = "org.claritylink.lab.ReceiverLifecycleKt"
    publication = adb("shell", "dalvikvm", "-cp", remote, entry, so, "publication")
    print(publication)
    assert "CL81_PASS dual=2 rejected=3" in publication


def test_api17_protocol(arm_protocol):
    adb, remote, so = arm_protocol
    result = adb("shell", "dalvikvm", "-cp", remote, "org.claritylink.lab.Api17LifecycleKt")
    print(result)
    assert "CL77_PASS cycles=12 workers=0" in result
    trace = adb("shell", "dalvikvm", "-cp", remote, "org.claritylink.lab.ReceiverLifecycleKt", so)
    print(trace)
    assert "CL80_PASS cycles=50 degraded=25 withdrawn=25 recovered=8" in trace
