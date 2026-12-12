"""Optional API17 x86 init-loader check using the existing isolated AVD.

The check launches /system/bin/sh with LD_PRELOAD. The loaded test library
runs the synthetic CF callback harness in its constructor, exits with Android
process teardown, and is loaded again in a fresh process. It does not attach to
JMCS, use Honda files, or represent receiver integration.
"""
from __future__ import annotations

import os
from pathlib import Path
import platform
import shutil
import subprocess
import time

import pytest

ROOT = Path(__file__).resolve().parents[3]
AVD_NAME = "cl-r12-api17-x86"


def test_api17_preload_process_loader(tmp_path: Path) -> None:
    if os.environ.get("CL_API17_PRELOAD_EMULATOR") != "1":
        pytest.skip("set CL_API17_PRELOAD_EMULATOR=1 to boot the existing isolated AVD")
    if platform.system() != "Linux" or platform.machine().lower() not in ("x86_64", "amd64"):
        pytest.skip("the installed API17 x86 AVD requires an x86_64 Linux emulator host")
    ndk = os.environ.get("ANDROID_NDK_HOME")
    sdk = os.environ.get("ANDROID_HOME") or os.environ.get("ANDROID_SDK_ROOT")
    avd_home = os.environ.get("ANDROID_AVD_HOME")
    if not all((ndk, sdk, avd_home)):
        pytest.skip("configured SDK, NDK and existing AVD paths are required")
    emulator = Path(sdk) / "emulator/emulator"
    adb = Path(sdk) / "platform-tools/adb"
    if not emulator.is_file() or not adb.is_file():
        pytest.skip("configured Android emulator tools are unavailable")
    if not (Path(avd_home) / f"{AVD_NAME}.ini").is_file():
        pytest.skip("existing API17 x86 AVD is unavailable")

    clang = Path(ndk) / "toolchains/llvm/prebuilt/linux-x86_64/bin/clang"
    if not clang.is_file():
        pytest.skip("configured NDK x86_64 toolchain is unavailable")
    library = tmp_path / "libclaritylink_api17_probe.so"
    script_dir = Path(__file__).resolve().parent
    native = ROOT / "src/claritylink-jmcs/native"
    command = [
        str(clang), "--target=i686-linux-android17", "-m32", "-std=c11",
        "-O1", "-fPIC", "-fvisibility=hidden", "-Wall", "-Wextra", "-Werror",
        "-shared", str(native / "info_augmentation.c"),
        str(native / "receiver_display_state.c"),
        str(script_dir / "arm_info_harness.c"),
        str(script_dir / "api17_preload_probe.c"), "-o", str(library),
    ]
    subprocess.run(command, check=True, capture_output=True, text=True, timeout=60)

    port = 5589
    proc = subprocess.Popen([
        str(emulator), "-avd", AVD_NAME, "-read-only", "-no-window",
        "-no-audio", "-no-boot-anim", "-no-snapshot-load", "-port", str(port),
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    serial = f"emulator-{port}"

    def adb_run(*args: str, timeout: int = 20) -> subprocess.CompletedProcess[str]:
        return subprocess.run([str(adb), "-s", serial, *args], capture_output=True,
                              text=True, timeout=timeout)

    try:
        ready = False
        deadline = time.monotonic() + 180
        while time.monotonic() < deadline and proc.poll() is None:
            try:
                result = adb_run("shell", "getprop", "sys.boot_completed", timeout=5)
                if result.returncode == 0 and result.stdout.strip() == "1":
                    ready = True
                    break
            except subprocess.TimeoutExpired:
                pass
            time.sleep(2)
        assert ready, "API17 AVD did not complete boot"
        version = adb_run("shell", "getprop", "ro.build.version.sdk")
        assert version.returncode == 0 and version.stdout.strip() == "17"
        pushed = adb_run("push", str(library), "/data/local/tmp/libclaritylink_api17_probe.so")
        assert pushed.returncode == 0, pushed.stderr
        adb_run("shell", "chmod", "755", "/data/local/tmp/libclaritylink_api17_probe.so",
                timeout=10)
        for _ in range(2):
            result = adb_run(
                "shell",
                "LD_PRELOAD=/data/local/tmp/libclaritylink_api17_probe.so "
                "/system/bin/sh -c 'exit 0'",
            )
            assert result.returncode == 0, result.stderr
            assert "CL_INFO_COMPANION_INIT_PASS" in result.stdout
            assert "CL_INFO_COMPANION_INIT_FAIL" not in result.stdout
    finally:
        try:
            adb_run("emu", "kill", timeout=5)
        except (OSError, subprocess.TimeoutExpired):
            proc.terminate()
        try:
            proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)
