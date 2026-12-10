"""Host loopback tests with modeled peer authorization and owned resources."""
from __future__ import annotations

from pathlib import Path
import shutil
import subprocess

import pytest

ROOT = Path(__file__).resolve().parents[3]
TRANSPORT = ROOT / "src/claritylink-jmcs/native/honda_setup_transport.c"
DISPATCH = ROOT / "src/claritylink-jmcs/native/setup_dispatch.c"
BRIDGE = ROOT / "src/claritylink-jmcs/native/honda_setup_bridge.c"
HARNESS = ROOT / "tests/jmcs/native/honda_setup_transport_harness.c"


def checked(command: list[str], timeout: int = 30) -> str:
    result = subprocess.run(command, check=False, capture_output=True, text=True,
                            timeout=timeout)
    if result.returncode != 0:
        pytest.fail(
            f"command failed with exit status {result.returncode}: {command!r}\n"
            f"stdout:\n{result.stdout}\nstderr:\n{result.stderr}"
        )
    return result.stdout


def test_generation_owned_loopback_transport_lifecycle(tmp_path: Path) -> None:
    clang = shutil.which("clang")
    if not clang:
        pytest.fail("clang required for native transport lifecycle test")
    exe = tmp_path / "honda_setup_transport"
    checked([clang, "-Wall", "-Wextra", "-Werror", "-UNDEBUG", "-std=c11",
             str(DISPATCH), str(BRIDGE), str(TRANSPORT), str(HARNESS),
             "-o", str(exe)])
    output = checked([str(exe)], timeout=10)
    assert "HONDA_SETUP_TRANSPORT_PASS" in output
