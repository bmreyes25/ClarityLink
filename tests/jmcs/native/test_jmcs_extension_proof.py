"""Verify the offline JMCS bridge build's API17 ARM ELF contract."""
from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import tempfile

import pytest

ROOT = Path(__file__).resolve().parents[3]
SCRIPT = ROOT / "tools/build_jmcs_extension_proof_api17.sh"
EXPORTS = {
    "cl_honda_setup_bridge_call",
    "cl_honda_setup_bridge_complete",
    "cl_honda_setup_bridge_delivery",
    "cl_honda_setup_bridge_parent_ended",
    "cl_info_copy_session_displays_with_owner_context",
    "cl_receiver_display_state_init",
    "cl_receiver_display_begin_session",
    "cl_receiver_display_set_capabilities",
    "cl_receiver_display_set_geometry",
    "cl_receiver_display_register_secondary",
    "cl_receiver_display_withdraw_secondary",
    "cl_receiver_display_end_session",
}


def checked(command: list[str], env: dict[str, str]) -> str:
    result = subprocess.run(command, env=env, text=True,
                            capture_output=True, check=False)
    assert result.returncode == 0, (
        f"{command!r} returned {result.returncode}\n"
        f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
    )
    return result.stdout


def test_api17_armv7_extension_elf_and_export_contract(tmp_path: Path) -> None:
    ndk = os.environ.get("ANDROID_NDK_HOME")
    if not ndk:
        pytest.skip("ANDROID_NDK_HOME is not configured")
    root = Path(os.environ.get("CLARITYLINK_STUDIO_ALIAS", Path.home() / "ClarityLinkStudio"))
    if not root.is_dir():
        pytest.skip("guarded USB Studio alias is unavailable")
    # The builder intentionally rejects artifacts outside the guarded Studio.
    # Keep this test's temporary output inside that same boundary.
    build_root = root / "build"
    build_root.mkdir(exist_ok=True)
    output_parent = tempfile.TemporaryDirectory(
        prefix="pytest-jmcs-extension-proof-", dir=build_root
    )
    output = Path(output_parent.name) / "native-proof"
    env = os.environ.copy()
    env["ANDROID_NDK_HOME"] = str(Path(ndk))
    env["TMPDIR"] = str(tmp_path)
    env["TMP"] = str(tmp_path)
    env["TEMP"] = str(tmp_path)
    env["CLARITYLINK_STUDIO_ALIAS"] = str(root)
    checked(["/bin/sh", str(SCRIPT), str(output)], env)

    artifact = output / "libcl_jmcs_native_41_proof.so"
    report = (output / "elf-report.txt").read_text()
    assert artifact.is_file()
    assert "Class:                             ELF32" in report
    assert "Machine:                           ARM" in report
    assert "Flags:                             0x5000200" in report
    assert "Description: VFPv3-D16" in report
    assert "Library soname: [libcl_jmcs_native_41_proof.so]" in report
    assert "(HASH)" in report  # Android 4.2's linker needs the SysV hash table.
    assert "(GNU_HASH)" in report  # Emitted additionally by the modern NDK.
    assert "(REL)" in report
    assert "(RELA)" not in report  # Android 4.2 Bionic rejects RELA.
    assert "(TEXTREL)" not in report
    assert "(RPATH)" not in report and "(RUNPATH)" not in report

    needed = set(re.findall(r"Shared library: \[(.+?)\]", report))
    assert needed == {"libc.so", "libdl.so"}
    dynamic = report.split("Symbol table '.dynsym'", 1)[-1]
    visible = {
        name for name in EXPORTS
        if re.search(rf"\bGLOBAL DEFAULT\s+\d+\s+{re.escape(name)}(?:@@CL_JMCS_NATIVE_41)?$",
                     dynamic, re.MULTILINE)
    }
    assert visible == EXPORTS
    undefined = [line for line in dynamic.splitlines() if " UND " in line]
    names = {
        fields[-1].split("@")[0]
        for line in undefined
        if (fields := line.split()) and fields[-1] != "UND"
    }
    assert names <= {
        "__cxa_atexit", "__cxa_finalize", "memset", "memcpy", "strlen",
        "__errno", "clock_gettime", "inet_pton", "socket", "fcntl", "close", "bind",
        "listen", "getsockname", "poll", "accept",
    }
    transport_imports = {
        "clock_gettime",
        "inet_pton", "socket", "fcntl", "close", "bind", "listen",
        "getsockname", "poll", "accept",
    }
    assert transport_imports <= names

    # Confirm the native transport imports exist in the pinned API17 NDK's
    # 32-bit Bionic symbol stubs. This is a toolchain contract check, not proof
    # against the private Honda runtime library or an installed receiver.
    prebuilt_root = Path(ndk) / "toolchains/llvm/prebuilt"
    api17_libc = next(
        (candidate for candidate in prebuilt_root.glob(
            "*/sysroot/usr/lib/arm-linux-androideabi/17/libc.so")
         if candidate.is_file()),
        None,
    )
    readelf = next(
        (candidate for candidate in prebuilt_root.glob("*/bin/llvm-readelf")
         if candidate.is_file()),
        None,
    )
    assert api17_libc is not None and readelf is not None
    libc_symbols = checked([str(readelf), "--dyn-syms", str(api17_libc)], env)
    api17_available = {
        fields[-1].split("@")[0]
        for line in libc_symbols.splitlines()
        if (fields := line.split()) and "GLOBAL" in fields and "UND" not in fields
    }
    assert (transport_imports | {"__errno", "memcpy", "strlen"}) <= api17_available
    assert names
    assert {"__cxa_atexit", "__cxa_finalize"} <= names
    relocations = set(re.findall(r"\b(R_ARM_[A-Z0-9_]+)\b", report))
    assert relocations <= {"R_ARM_RELATIVE", "R_ARM_JUMP_SLOT"}
    assert relocations
    assert (output / "SHA256SUMS").read_text().split()[0]

    # Local USB verification can bind the imports to the preserved Honda
    # libraries. Public CI does not receive proprietary files and therefore
    # checks only the explicit Android libc/libdl import surface above.
    system_lib_dir = os.environ.get("CL_JMCS_SYSTEM_LIB_DIR")
    target_readelf = os.environ.get("CL_JMCS_LLVM_READELF")
    if system_lib_dir and target_readelf:
        available: set[str] = set()
        for library in ("libc.so", "libdl.so"):
            symbols = checked([target_readelf, "--dyn-syms", str(Path(system_lib_dir) / library)], env)
            for line in symbols.splitlines():
                fields = line.split()
                if "GLOBAL" in fields and "UND" not in fields and fields:
                    available.add(fields[-1].split("@")[0])
        assert names <= available


def test_build_rejects_non_usb_output_before_creating_it(tmp_path: Path) -> None:
    root = Path(os.environ.get("CLARITYLINK_STUDIO_ALIAS", Path.home() / "ClarityLinkStudio"))
    if not root.is_dir():
        pytest.skip("guarded USB Studio alias is unavailable")
    outside = Path("/tmp") / f"cl-jmcs-native-41-{os.getpid()}-{tmp_path.name}"
    if outside.exists():
        pytest.skip("unique negative-test path already exists")
    env = os.environ.copy()
    env["CLARITYLINK_STUDIO_ALIAS"] = str(root)
    result = subprocess.run(["/bin/sh", str(SCRIPT), str(outside)], env=env,
                            text=True, capture_output=True, check=False)
    assert result.returncode != 0
    assert "Output directory must resolve inside" in result.stderr
    assert not outside.exists()
