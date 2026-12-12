"""Host lifecycle/sanitizer and API17 ARM ABI checks for receiver state."""
from __future__ import annotations

import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

import pytest

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/claritylink-jmcs/native/receiver_display_state.c"
HARNESS = ROOT / "tests/jmcs/native/test_receiver_display_state.c"
REQUIRED = os.environ.get("CL_NATIVE_REQUIRE_TARGET") == "1"


def checked(command: list[str], *, timeout: int = 30) -> subprocess.CompletedProcess[str]:
    try:
        return subprocess.run(command, check=True, capture_output=True, text=True,
                              timeout=timeout)
    except subprocess.CalledProcessError as exc:
        pytest.fail(f"command failed ({exc.returncode}): {command!r}\n"
                    f"stdout:\n{exc.stdout}\nstderr:\n{exc.stderr}")


def unavailable(reason: str) -> None:
    if REQUIRED:
        pytest.fail(f"required native check unavailable: {reason}")
    pytest.skip(reason)


def test_receiver_display_state_host_corefoundation_sanitized(tmp_path: Path) -> None:
    if sys.platform != "darwin":
        unavailable("host CoreFoundation lifecycle runtime requires macOS")
    clang = shutil.which("clang")
    if not clang:
        unavailable("clang unavailable")
    executable = tmp_path / "receiver_display_state_test"
    checked([clang, "-Wall", "-Wextra", "-Werror", "-UNDEBUG", "-std=c11",
             "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
             str(HARNESS), str(SOURCE), "-framework", "CoreFoundation",
             "-o", str(executable)])
    result = checked([str(executable)], timeout=10)
    assert "RECEIVER_DISPLAY_STATE_PASS" in result.stdout


def test_receiver_display_state_api17_armv7_object(tmp_path: Path) -> None:
    ndk = os.environ.get("ANDROID_NDK_HOME")
    if not ndk:
        unavailable("set ANDROID_NDK_HOME to compile the API17 target object")
    machine = platform.machine().lower()
    tags = (["darwin-arm64", "darwin-x86_64"] if sys.platform == "darwin" and
            machine in ("arm64", "aarch64") else ["darwin-x86_64", "darwin-arm64"]
            if sys.platform == "darwin" else ["linux-x86_64", "linux-aarch64"])
    tool_dir = next((Path(ndk) / "toolchains/llvm/prebuilt" / tag / "bin"
                     for tag in tags
                     if (Path(ndk) / "toolchains/llvm/prebuilt" / tag / "bin").is_dir()), None)
    if not tool_dir:
        unavailable("no matching NDK host tool directory")
    suffix = ".exe" if sys.platform == "win32" else ""
    clang = tool_dir / f"clang{suffix}"
    readelf = tool_dir / f"llvm-readelf{suffix}"
    if not clang.is_file() or not readelf.is_file():
        unavailable("NDK Clang/readelf unavailable")
    obj = tmp_path / "receiver_display_state.armv7.o"
    checked([str(clang), "--target=armv7a-linux-androideabi17", "-mthumb",
             "-mfloat-abi=soft", "-O1", "-fPIC", "-Wall", "-Wextra",
             "-Werror", "-std=c11", "-c", str(SOURCE), "-o", str(obj)])
    header = checked([str(readelf), "-h", str(obj)]).stdout
    assert "Class:                             ELF32" in header
    assert "Machine:                           ARM" in header
    assert "Flags:                             0x5000000" in header
