"""Opt-in offline build of PlayPort protocol, with no identity or phone input."""
import json
import os
from pathlib import Path
import re
import subprocess
import uuid

import pytest

from api17_compat import copy_protocol


@pytest.mark.parametrize("mode", ["--debug", "--release"])
def test_api17_protocol(tmp_path, mode):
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
    remote = "/data/local/tmp/cl77-" + uuid.uuid4().hex + ".dex"
    try:
        adb("push", dex, remote)
        result = adb("shell", "dalvikvm", "-cp", remote, "org.claritylink.lab.Api17LifecycleKt")
        print(result)
        assert "CL77_PASS cycles=12 workers=0" in result
        trace = adb("shell", "dalvikvm", "-cp", remote, "org.claritylink.lab.ReceiverLifecycleKt")
        print(trace)
        assert "CL78_PASS cycles=50 recovered=5" in trace
    finally:
        assert not adb("shell", "rm", remote)
