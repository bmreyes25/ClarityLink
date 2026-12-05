#!/usr/bin/env python3
"""Fail-closed launcher for the preserved API17 ARMv7 emulator on ClarityLink USB."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import socket
import subprocess
import sys
import time

STUDIO = Path("/Volumes/ClarityLink USB Drive/ClarityLinkStudio")
SDK = STUDIO / "tool-cache/android-sdk"
EMULATOR = STUDIO / "tool-cache/android-emulator-30.0.26/emulator/emulator"
EMULATOR_ARCHIVE = STUDIO / "tool-cache/android-emulator-30.0.26/emulator-darwin-6885378.zip"
IMAGE = SDK / "system-images/android-17/google_apis/armeabi-v7a"
AVD_HOME = STUDIO / "android-emulators/legacy-api17/avd"
AVD = AVD_HOME / "ClarityLink-API17-ARMv7.avd"
STATE = STUDIO / "android-emulators/legacy-api17/runtime-state.json"
LOG = STUDIO / "research-private/ClarityLink-API17-ARMv7/emulator.log"
EXPECTED = {
    EMULATOR_ARCHIVE: "39b823d19fc212426c693419bf9cae47cf65fb8ec3bd3bda0cbb210b7572074d",
    EMULATOR: "c728a1fa232a8c269776a9b0bf3814367977716d02d22db8af748ad26003d0e3",
    IMAGE / "system.img": "0c74b8c045db9b5fdfc63dd256153ef9714722b9d98709193160cfef46b3d700",
    IMAGE / "userdata.img": "4c5d37f28002c027c21a563ea6ce6becca3d2668f22463b50c0d4de43ef3508e",
    IMAGE / "kernel-qemu": "c0fb84b0ed4444a56abd3201bb1b13b3d8e664d50d604d7b82a54482d1be8bd6",
    IMAGE / "ramdisk.img": "b20c1b67214c177fb258e6c8981ddb5a98a70b0536df91f9ce5afa71acbf2831",
    IMAGE / "source.properties": "5c144849f64075c15984547295fa06a924ad4e4b505d5aec5fdeec1f4016512d",
}
AVD_NAME = "ClarityLink-API17-ARMv7"


def sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def verify_inputs():
    for path, expected in EXPECTED.items():
        if not path.is_file() or sha256(path) != expected:
            raise RuntimeError("missing or hash-mismatched lab input: " + str(path))
    required = ["userdata.img", "kernel-qemu", "ramdisk.img", "source.properties"]
    for name in required:
        if not (IMAGE / name).is_file():
            raise RuntimeError("missing API17 ARM image file: " + name)
    if not (AVD / "config.ini").is_file():
        raise RuntimeError("preserved AVD config is missing; refusing to recreate AVD")


def prepare():
    verify_inputs()
    # Existing user data/config are immutable here. Only synthesize a missing pointer
    # file when the AVD directory itself is already present and nonempty.
    pointer = AVD_HOME / (AVD_NAME + ".ini")
    if AVD.exists() and any(AVD.iterdir()) and not pointer.exists():
        AVD_HOME.mkdir(parents=True, exist_ok=True)
        pointer.write_text("avd.ini.encoding=UTF-8\npath=" + str(AVD) + "\npath.rel=avd/" + AVD_NAME + ".avd\n", encoding="utf-8")
    if not pointer.is_file():
        raise RuntimeError("AVD pointer metadata is missing and cannot be safely reconstructed")
    verify_inputs()
    print("API17 ARMv7 emulator and image hashes verified; existing AVD preserved.")


def adb_path():
    path = SDK / "platform-tools/adb"
    if not path.is_file():
        raise RuntimeError("USB SDK adb is unavailable")
    return str(path)


def adb(serial, *args, timeout=20):
    if not serial.startswith("emulator-"):
        raise RuntimeError("refusing non-emulator ADB serial")
    return subprocess.run([adb_path(), "-s", serial, *args], check=True,
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                          text=True, timeout=timeout).stdout.strip()


def free_port(port):
    for candidate in (port, port + 1):
        with socket.socket() as sock:
            try:
                sock.bind(("127.0.0.1", candidate))
            except OSError:
                return False
    return True


def start(timeout):
    prepare()
    if STATE.exists():
        raise RuntimeError("runtime state exists; inspect with health or stop before another start")
    devices = subprocess.run([adb_path(), "devices"], check=True, capture_output=True,
                             text=True, timeout=15).stdout.splitlines()[1:]
    if any(line.split() for line in devices):
        raise RuntimeError("pre-existing ADB target present; refusing to share emulator session")
    AVD_HOME.mkdir(parents=True, exist_ok=True)
    LOG.parent.mkdir(parents=True, exist_ok=True)
    port = next((p for p in range(5580, 5680, 2) if free_port(p)), None)
    if port is None:
        raise RuntimeError("no free isolated emulator console/ADB port pair")
    env = os.environ.copy()
    env.update({"ANDROID_HOME": str(SDK), "ANDROID_SDK_ROOT": str(SDK),
                "ANDROID_AVD_HOME": str(AVD_HOME),
                "ANDROID_USER_HOME": str(STUDIO / "android-emulators/legacy-api17")})
    command = ["/usr/bin/arch", "-x86_64", str(EMULATOR), "-avd", AVD_NAME,
               "-port", str(port), "-no-snapshot", "-no-audio", "-no-window",
               "-no-boot-anim", "-gpu", "swiftshader_indirect", "-accel", "off"]
    log = LOG.open("ab")
    process = subprocess.Popen(command, env=env, cwd=str(EMULATOR.parent),
                               stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT,
                               start_new_session=True)
    state = {"pid": process.pid, "port": port, "serial": "emulator-" + str(port),
             "command": command, "started_unix": int(time.time())}
    STATE.write_text(json.dumps(state, indent=2) + "\n", encoding="utf-8")
    os.chmod(STATE, 0o600)
    serial = state["serial"]
    deadline = time.monotonic() + timeout
    try:
        subprocess.run([adb_path(), "-s", serial, "wait-for-device"], timeout=timeout,
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        while time.monotonic() < deadline:
            try:
                if boot_ready(serial):
                    health(serial)
                    return
            except (subprocess.SubprocessError, RuntimeError):
                pass
            time.sleep(2)
        raise RuntimeError("API17 guest boot did not complete before timeout")
    except Exception:
        print("emulator left running for explicit inspection; state=" + str(STATE), file=sys.stderr)
        raise


def health(serial=None):
    if STATE.is_file():
        state = json.loads(STATE.read_text(encoding="utf-8"))
        serial = serial or state["serial"]
        if serial != state["serial"]:
            raise RuntimeError("requested ADB serial differs from owned lab target")
        verify_owned_process(state)
    if not serial:
        raise RuntimeError("no owned emulator state; start the preserved AVD first")
    props = {key: adb(serial, "shell", "getprop", key) for key in
             ("ro.kernel.qemu", "ro.build.version.release", "ro.build.version.sdk",
              "ro.product.cpu.abi", "sys.boot_completed", "init.svc.bootanim")}
    if (props["ro.kernel.qemu"], props["ro.build.version.release"], props["ro.build.version.sdk"],
        props["ro.product.cpu.abi"]) != ("1", "4.2.2", "17", "armeabi-v7a"):
        raise RuntimeError("unexpected guest identity/properties: " + repr(props))
    packages = adb(serial, "shell", "pm", "list", "packages", timeout=90)
    if "package:android" not in packages:
        raise RuntimeError("package manager is not ready")
    package_service = adb(serial, "shell", "service", "check", "package")
    if "found" not in package_service:
        raise RuntimeError("package Binder service is not ready")
    if props["sys.boot_completed"] != "1" and props["init.svc.bootanim"] != "stopped":
        raise RuntimeError("guest has neither boot-complete property nor stopped boot animation")
    adb(serial, "shell", "settings", "put", "global", "overlay_display_devices", "800x480/160")
    display = adb(serial, "shell", "dumpsys", "display", timeout=30)
    cpu = adb(serial, "shell", "cat", "/proc/cpuinfo", timeout=20)
    print(json.dumps({"serial": serial, "properties": props,
                      "boot_state": ("sys.boot_completed=1" if props["sys.boot_completed"] == "1"
                                     else "framework/package services ready; sys.boot_completed unset"),
                      "package_manager": "ready", "secondary_overlay_requested": True,
                      "secondary_display_listed": "Display 1" in display or "displayId=1" in display,
                      "guest_cpuinfo": cpu[:4000]}, indent=2))


def boot_ready(serial):
    boot = adb(serial, "shell", "getprop", "sys.boot_completed", timeout=10)
    if boot == "1":
        return True
    animation = adb(serial, "shell", "getprop", "init.svc.bootanim", timeout=10)
    if animation != "stopped":
        return False
    packages = adb(serial, "shell", "pm", "list", "packages", timeout=45)
    service = adb(serial, "shell", "service", "check", "package", timeout=10)
    return "package:android" in packages and "found" in service


def verify_owned_process(state):
    pid, port = int(state["pid"]), int(state["port"])
    actual = subprocess.run(["/bin/ps", "-p", str(pid), "-o", "command="],
                            check=True, capture_output=True, text=True).stdout
    if (str(EMULATOR.parent) not in actual or "qemu-system-armel-headless" not in actual or
            "-avd " + AVD_NAME not in actual or "-port " + str(port) not in actual):
        raise RuntimeError("PID no longer identifies the recorded API17 ARM emulator")


def stop():
    if not STATE.is_file():
        raise RuntimeError("no owned emulator state; refusing broad shutdown")
    state = json.loads(STATE.read_text(encoding="utf-8"))
    pid, serial = int(state["pid"]), state["serial"]
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        STATE.unlink()
        print("owned emulator already stopped")
        return
    verify_owned_process(state)
    adb(serial, "shell", "settings", "put", "global", "overlay_display_devices", "")
    adb(serial, "emu", "kill", timeout=10)
    deadline = time.monotonic() + 30
    while time.monotonic() < deadline:
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            STATE.unlink(); print("owned API17 emulator stopped"); return
        time.sleep(1)
    raise RuntimeError("emulator did not stop; state preserved for inspection")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("prepare", "start", "health", "stop"))
    parser.add_argument("--timeout", type=int, default=600)
    args = parser.parse_args()
    {"prepare": prepare, "start": lambda: start(args.timeout),
     "health": health, "stop": stop}[args.action]()


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print("legacy API17 lab error: " + str(error), file=sys.stderr)
        sys.exit(2)
