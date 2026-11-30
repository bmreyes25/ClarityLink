"""Fixed-scope, legacy-ADB collector for one CL-T111-CAR-TEST-29 session.

Only the supported CLI is a collection interface. It never enumerates devices,
uses root, changes target state, attaches to a process, or persists raw logcat or
dumpsys output. Test doubles are accepted only by the Python test suite.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
from typing import Any, Callable, Protocol

from collector import FixedAdb, SafetyStop, parse_ps_jmcs
from diagnostic_results import analyze_records, classify_result
from parsers import summarize_diagnostic_logs


EXPERIMENT = "CL-T111-CAR-TEST-29"
EXPECTED_PROPERTIES = {
    "ro.build.version.release": "4.2.2",
    "ro.build.version.sdk": "17",
    "ro.product.model": "MY16ADA",
    "ro.product.device": "vcm30t30a",
    "ro.product.board": "Andromeda",
    "ro.hardware": "vcm30t30",
}
BUILD_PROPERTIES = ("ro.build.display.id", "ro.build.id")
RECEIVER_SHA256 = "cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232"
MAX_SMALL = 64 * 1024
MAX_PS = 512 * 1024
MAX_DUMPSYS = 1024 * 1024
MAX_LOGCAT = 1024 * 1024
MAX_SESSION_OUTPUT = 32 * 1024 * 1024
TIMEOUT_SMALL = 5
TIMEOUT_DUMPSYS = 10
TIMEOUT_LOGCAT = 10
RECEIVER_MARKERS = (
    "jmcs", "carplayservice", "externaldisplay", "navigation",
    "displayid", "display 1", "surfaceflinger", "type110", "type111",
    "accepted feature", "capability", "started service", "connection",
)
FIXED_PHASES = {
    "baseline": (
        ("ps", (), TIMEOUT_SMALL, MAX_PS),
        ("logcat", (), TIMEOUT_LOGCAT, MAX_LOGCAT),
        ("dumpsys", ("window",), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
        ("dumpsys", ("activity", "services"), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
    ),
    "connected": (
        ("ps", (), TIMEOUT_SMALL, MAX_PS),
        ("logcat", (), TIMEOUT_LOGCAT, MAX_LOGCAT),
        ("dumpsys", ("window",), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
        ("dumpsys", ("activity", "services"), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
    ),
    "restoration": (
        ("ps", (), TIMEOUT_SMALL, MAX_PS),
        ("logcat", (), TIMEOUT_LOGCAT, MAX_LOGCAT),
        ("dumpsys", ("window",), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
        ("dumpsys", ("activity", "services"), TIMEOUT_DUMPSYS, MAX_DUMPSYS),
    ),
}


class Reader(Protocol):
    serial: str
    records: list[dict[str, Any]]
    def run(self, operation: str, *args: str, timeout: int, max_bytes: int) -> tuple[int, bytes, bytes]: ...


def utc_now() -> str:
    return datetime.now(timezone.utc).isoformat()


def receiver_markers(text: str) -> dict[str, int]:
    lower = text.lower()
    return {marker: lower.count(marker) for marker in RECEIVER_MARKERS if marker in lower}


def same_line_cooccurrence(text: str) -> dict[str, int]:
    labels = ("jmcs", "carplayservice", "externaldisplay", "navigation",
              "type110", "type111", "displayid", "accepted feature")
    pairs: dict[str, int] = {}
    for line in text.lower().splitlines():
        present = [label for label in labels if label in line]
        for i, left in enumerate(present):
            for right in present[i + 1:]:
                key = f"{left}+{right}"
                pairs[key] = pairs.get(key, 0) + 1
    return pairs


def _host_status(reader: Reader) -> str:
    if not reader.records:
        return "SUCCESS"
    result = str(reader.records[-1].get("result", "success")).lower()
    return {
        "timeout": "TIMEOUT", "output_limit": "OUTPUT_LIMIT",
        "command_unavailable": "COMMAND_UNAVAILABLE",
        "permission_denied": "PERMISSION_DENIED",
        "transport_failure": "ADB_TRANSPORT_FAILURE",
        "process_identity_change": "PROCESS_IDENTITY_CHANGE",
    }.get(result, "SUCCESS")


def safe_output_root(root: Path, repo: Path) -> Path:
    root = root.expanduser()
    if root.is_symlink():
        raise SafetyStop("private output root must not be a symlink")
    resolved = root.resolve()
    if resolved == repo.resolve() or repo.resolve() in resolved.parents:
        raise SafetyStop("private evidence output must be outside the repository")
    if not resolved.exists():
        resolved.mkdir(parents=True, mode=0o700)
    if not resolved.is_dir() or resolved.stat().st_uid != os.getuid():
        raise SafetyStop("private output root must be an owner-owned directory")
    os.chmod(resolved, 0o700)
    return resolved


def create_run_directory(root: Path) -> Path:
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")
    path = root / f"{EXPERIMENT}-{stamp}"
    path.mkdir(mode=0o700)
    os.chmod(path, 0o700)
    return path


class SessionCollector:
    def __init__(self, reader: Reader, *, output_root: Path,
                 input_fn: Callable[[str], str] = input,
                 output_fn: Callable[[str], None] = print,
                 host_hash_pull: Callable[[str, Path], tuple[str, int, str]] | None = None):
        self.reader = reader
        self.output_root = output_root
        self.input = input_fn
        self.output = output_fn
        self.host_hash_pull = host_hash_pull
        self.records: list[dict[str, Any]] = []
        self.phases: dict[str, dict[str, Any]] = {}
        self.started_utc = utc_now()
        self.run_dir: Path | None = None
        self.stop_reason: str | None = None
        self.final_status = "INCOMPLETE"
        self.total_output_bytes = 0
        self.blocked_operations: dict[tuple[str, tuple[str, ...]], str] = {}
        self.max_session_output = MAX_SESSION_OUTPUT

    def _run_one(self, phase: str, operation: str, args: tuple[str, ...],
                 timeout: int, ceiling: int) -> dict[str, Any]:
        key = (operation, args)
        if key in self.blocked_operations:
            result = {"phase": phase, "operation": operation, "arguments": list(args),
                      "exit_status": None, "classification": "NOT_RETRIED_PRIOR_DENIAL",
                      "prior_classification": self.blocked_operations[key],
                      "stdout_bytes": 0, "stderr_bytes": 0}
            self.records.append(result)
            return result
        code, stdout, stderr = self.reader.run(operation, *args, timeout=timeout,
                                                max_bytes=ceiling)
        self.total_output_bytes += len(stdout) + len(stderr)
        text_out = stdout.decode("utf-8", "replace")
        text_err = stderr.decode("utf-8", "replace")
        host_status = _host_status(self.reader)
        classified = analyze_records([{
            "operation": operation + (" " + " ".join(args) if args else ""),
            "stdout": text_out, "stderr": text_err,
            "host_status": host_status, "exit_status": code,
        }])["results"][0]["classification"]
        result: dict[str, Any] = {
            "phase": phase, "operation": operation, "arguments": list(args),
            "started_utc": (self.reader.records[-1].get("started_utc")
                            if self.reader.records else None),
            "exit_status": code, "classification": classified,
            "stdout_bytes": len(stdout), "stdout_sha256": hashlib.sha256(stdout).hexdigest(),
            "stderr_bytes": len(stderr), "stderr_sha256": hashlib.sha256(stderr).hexdigest(),
        }
        if classified in {"ADB_TRANSPORT_FAILURE", "TIMEOUT", "OUTPUT_LIMIT"}:
            result["fatal"] = True
        if self.total_output_bytes > self.max_session_output:
            result["classification"] = "SESSION_OUTPUT_LIMIT"
            result["fatal"] = True
        if classified in {
                "MISSING_EXECUTABLE", "UNSUPPORTED_COMMAND_SYNTAX",
                "DIAGNOSTIC_INTERFACE_MISSING", "PERMISSION_DENIED",
                "UNSUPPORTED_KERNEL_FUNCTIONALITY", "VENDOR_ACCESS_RESTRICTION",
                "FILESYSTEM_RESTRICTION", "SELINUX_DENIAL"}:
            self.blocked_operations[key] = classified
        if operation == "property":
            result["value"] = text_out.strip()[:256]
        elif operation == "id":
            match = re.search(r"uid=(\d+)\(([^)]*)\)", text_out)
            result["uid"] = match.group(1) if match else None
            result["identity_label"] = match.group(2) if match else None
        elif operation == "hash-jmcs":
            digest = re.fullmatch(
                r"([0-9a-f]{64})\s+/system/bin/jmcs\s*", text_out.strip())
            result["jmcs_sha256"] = digest.group(1) if digest else None
            result["jmcs_hash_match"] = bool(digest and digest.group(1) == RECEIVER_SHA256)
            result["jmcs_hash_parse"] = "MATCH" if result["jmcs_hash_match"] else "UNVERIFIED"
        elif operation == "ps":
            try:
                pids = parse_ps_jmcs(text_out)
            except Exception:
                pids = ()
            result["jmcs_process_count"] = len(pids)
            result["jmcs_pid"] = pids[0] if len(pids) == 1 else None
        elif operation == "logcat":
            try:
                result["diagnostic_summary"] = summarize_diagnostic_logs(stdout)
            except (ValueError, UnicodeError):
                result["diagnostic_summary"] = {
                    "status": "analysis_limit", "input_bytes": len(stdout),
                    "input_sha256": hashlib.sha256(stdout).hexdigest(),
                    "event_counts": {}, "type111_status": "LOGS_INCOMPLETE",
                }
            result["interpretation_limit"] = (
                "log markers show only text present in this bounded log excerpt; no marker does not mean no negotiation")
        elif operation == "dumpsys":
            result["marker_counts"] = receiver_markers(text_out)
            result["same_line_marker_cooccurrence"] = same_line_cooccurrence(text_out)
            result["interpretation_limit"] = (
                "marker counts do not prove display ownership, accepted capability, or Type111 admission")
        self.records.append(result)
        return result

    def _collect_phase(self, phase: str) -> bool:
        phase_rows = []
        self.phases[phase] = {"started_utc": utc_now(), "connection_state": phase}
        for operation, args, timeout, ceiling in FIXED_PHASES[phase]:
            row = self._run_one(phase, operation, args, timeout, ceiling)
            phase_rows.append(row)
            if row.get("fatal"):
                self.phases[phase]["operations"] = phase_rows
                self.stop_reason = f"{phase} stopped on {row['classification']} during {operation}"
                return False
        self.phases[phase]["finished_utc"] = utc_now()
        self.phases[phase]["operations"] = phase_rows
        return True

    def _identity_gate(self) -> bool:
        values: dict[str, str] = {}
        for key, expected in EXPECTED_PROPERTIES.items():
            row = self._run_one("identity", "property", (key,), TIMEOUT_SMALL, MAX_SMALL)
            value = str(row.get("value", ""))
            values[key] = value
            if row.get("fatal") or row["classification"] not in {
                    "SUCCESS_OR_UNRECOGNIZED_TARGET_OUTPUT", "EMPTY_OR_NOT_INITIALIZED"}:
                self.stop_reason = f"target identity unavailable: {key} ({row['classification']})"
                return False
            if value != expected:
                self.stop_reason = f"target identity mismatch: {key}"
                row["classification"] = "IDENTITY_MISMATCH"
                return False
        self.phases["target_identity"] = {"required_properties": values}
        id_row = self._run_one("identity", "id", (), TIMEOUT_SMALL, MAX_SMALL)
        if id_row.get("fatal") or id_row.get("uid") != "2000" or id_row.get("identity_label") != "shell":
            self.stop_reason = "unexpected or unavailable ordinary ADB shell identity"
            id_row["classification"] = "UNEXPECTED_PRIVILEGE_OR_IDENTITY"
            return False
        # Read all candidate software build properties, then require at least
        # one exact archived value. This avoids guessing a single vendor key.
        build_values = {}
        for key in BUILD_PROPERTIES:
            row = self._run_one("identity", "property", (key,), TIMEOUT_SMALL, MAX_SMALL)
            build_values[key] = row.get("value", "")
            if row.get("fatal"):
                self.stop_reason = f"target identity read stopped: {key} ({row['classification']})"
                return False
            if row["classification"] in {
                    "MISSING_EXECUTABLE", "UNSUPPORTED_COMMAND_SYNTAX",
                    "PERMISSION_DENIED"}:
                break
        self.phases["target_identity"]["software_build_properties"] = build_values
        self.phases["target_identity"]["software_build_match"] = any(
            value == "1.F1A2.45" for value in build_values.values())
        row = self._run_one("identity", "hash-jmcs", (), TIMEOUT_SMALL, MAX_SMALL)
        if row.get("fatal"):
            self.stop_reason = f"receiver identity read stopped: {row['classification']}"
            return False
        if row.get("jmcs_hash_match"):
            self.phases["target_identity"]["receiver_artifact_match"] = True
        elif row["classification"] in {"MISSING_EXECUTABLE", "UNSUPPORTED_COMMAND_SYNTAX"} and self.host_hash_pull:
            digest, status, classification = self.host_hash_pull(
                self.reader.serial, self.run_dir or self.output_root)
            pull_row = {
                "phase": "identity", "operation": "fixed_adb_pull_jmcs_then_host_sha256",
                "arguments": ["/system/bin/jmcs"], "exit_status": status,
                "classification": classification, "jmcs_sha256": digest or None,
                "jmcs_hash_match": digest == RECEIVER_SHA256,
            }
            self.records.append(pull_row)
            self.phases["target_identity"]["receiver_artifact_match"] = digest == RECEIVER_SHA256
            if classification in {"ADB_TRANSPORT_FAILURE", "TIMEOUT", "OUTPUT_LIMIT"}:
                self.stop_reason = f"host-side jmcs hash pull stopped: {classification}"
                return False
        else:
            self.phases["target_identity"]["receiver_artifact_match"] = False
        self.phases["target_identity"]["identity_complete"] = True
        self.phases["target_identity"]["installed_analysis_artifact_applicable"] = bool(
            self.phases["target_identity"]["software_build_match"]
            and self.phases["target_identity"]["receiver_artifact_match"])
        return True

    def run(self) -> str:
        repo = Path(__file__).resolve().parents[2]
        self.run_dir = create_run_directory(safe_output_root(self.output_root, repo))
        try:
            self.output(owner_disclosure(self.reader.serial))
            if self.input("Type YES to authorize this exact T01-T05 scope, NOT YET, or CANCEL: ").strip() != "YES":
                self.stop_reason = "owner did not authorize scope"
                self.final_status = "NOT_AUTHORIZED"
                return self.final_status
            if self.input("Confirm outdoors, stationary in Park, parking brake set, owner present, power ON with READY absent and brake pedal not pressed, factory displays normal and no abnormal warnings. Is the Honda ready for this experiment? Type YES, NOT YET, or CANCEL: ").strip() != "YES":
                self.stop_reason = "Honda readiness was not confirmed"
                self.final_status = "NOT_READY"
                return self.final_status
            if not self._identity_gate():
                self.final_status = "IDENTITY_STOP"
                return self.final_status
            if not self._collect_phase("baseline"):
                self.final_status = "SAFE_ABORT"
                return self.final_status
            if self.input("Connect the iPhone normally and wait for factory CarPlay. Confirm displays/audio remain normal; type CONNECTED: ").strip() != "CONNECTED":
                self.stop_reason = "connected-state transition was not confirmed"
                self.final_status = "SAFE_ABORT"
                return self.final_status
            if not self._collect_phase("connected"):
                self.final_status = "SAFE_ABORT"
                return self.final_status
            if self.input("Disconnect CarPlay normally, wait for factory UI restoration, and type DISCONNECTED: ").strip() != "DISCONNECTED":
                self.stop_reason = "disconnect/restoration transition was not confirmed"
                self.final_status = "SAFE_ABORT"
                return self.final_status
            if not self._collect_phase("restoration"):
                self.final_status = "SAFE_ABORT"
                return self.final_status
            if self.input("Confirm factory Navigation, cluster, center display, warnings, and audio are normal. Type RESTORED or STOP: ").strip() != "RESTORED":
                self.stop_reason = "owner did not confirm normal factory restoration"
                self.final_status = "RESTORATION_UNCONFIRMED"
                return self.final_status
            self.phases["restoration"]["owner_factory_restoration"] = "confirmed"
            self.final_status = "COLLECTED_REVIEW_REQUIRED"
            return self.final_status
        except KeyboardInterrupt:
            self.stop_reason = "owner interrupted the collector; no retry attempted"
            self.final_status = "SAFE_ABORT"
            return self.final_status
        except (OSError, ValueError, EOFError, SafetyStop, subprocess.TimeoutExpired) as exc:
            self.stop_reason = f"{type(exc).__name__}: details withheld"
            self.final_status = "SAFE_ABORT"
            return self.final_status
        finally:
            self._finalize(self.final_status)

    def _finalize(self, status: str) -> None:
        if self.run_dir is None:
            return
        payload = {
            "schema": "claritylink-car-test-29-capture-v1",
            "experiment": EXPERIMENT, "started_utc": self.started_utc,
            "finished_utc": utc_now(), "session_status": status,
            "target_binding": "exact owner-specified serial; value intentionally not stored",
            "connection_phases": self.phases, "results": self.records,
            "stop_reason": self.stop_reason,
            "privacy": "raw stdout/stderr, raw logs, serial, phone content and authentication material are not persisted",
            "root_used": False,
            "pid_lifecycle": self._pid_lifecycle(),
        }
        path = self.run_dir / "capture.json"
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(payload, stream, indent=2, sort_keys=True)
            stream.write("\n")
        self.output(f"Private capture: {path}")
        self.output(f"Session status: {status}; raw command output was not saved.")

    def _pid_lifecycle(self) -> dict[str, Any]:
        snapshots = {}
        for phase in ("baseline", "connected", "restoration"):
            row = next((item for item in self.phases.get(phase, {}).get("operations", [])
                        if item.get("operation") == "ps"), None)
            snapshots[phase] = (None if row is None else {
                "count": row.get("jmcs_process_count"), "pid": row.get("jmcs_pid")})
        return {"snapshots": snapshots,
                "interpretation": "PID/count changes are process-list observations only; they do not establish stream ownership or receiver lifecycle semantics"}


def owner_disclosure(serial: str) -> str:
    return (
        f"{EXPERIMENT}: exact ADB endpoint supplied privately: {serial}. Fixed actions: compare Android/device/build properties and ordinary shell identity; attempt one BusyBox hash of /system/bin/jmcs (fixed adb pull + host hash only if the hash utility is missing); take bounded ps/logcat, `dumpsys window`, and `dumpsys activity services` snapshots at disconnected baseline, normal CarPlay connected, and post-disconnect restoration. This targets lifecycle relationships missing from prior inventories; it does not repeat display enumeration or SurfaceFlinger layer inventory. No device enumeration, su, root, maps/FDs, process attachment, writes, warning triggers, or alternate transport. Each command is bounded to 1 MiB (ps 512 KiB), with 5–10 second timeouts, 16 MiB maximum for the temporary jmcs download, and a 32 MiB collection-output ceiling. Logs/window/service output are analyzed in memory; only sanitized marker counts, classifications, hashes, and original exit codes are saved mode 0600 outside Git. Expected side effects are read-only ADB shell work and local private files; a fixed adb pull reads only `/system/bin/jmcs` and deletes its local temporary copy after hashing. Stop on mismatch, ADB disconnect, timeout/output cap, abnormal vehicle/display/audio/warning behavior, or unclear restoration. The reviewed power state is ON with READY absent and brake pedal not pressed. Restoration is ordinary CarPlay disconnect and owner verification of factory displays/audio; ordinary power-off only after normal restoration. No automatic restart or retry. This is one exact-session Level 2 diagnostic scope; proportionate review and one fresh session approval/readiness YES are required. Endpoint value is not persisted.")


def dry_run(serial: str) -> dict[str, Any]:
    operations = []
    for phase, rows in FIXED_PHASES.items():
        for operation, args, timeout, cap in rows:
            operations.append({"phase": phase, "operation": operation, "arguments": list(args),
                               "timeout_seconds": timeout, "output_limit_bytes": cap,
                               "argv": list(FixedAdb.plan_without_adb_lookup(serial, operation, args))})
    identity_ops = [("property", (key,)) for key in EXPECTED_PROPERTIES]
    identity_ops += [("id", ())]
    identity_ops += [("property", (key,)) for key in BUILD_PROPERTIES]
    identity_ops += [("hash-jmcs", ())]
    for operation, args in identity_ops:
        operations.append({"phase": "identity", "operation": operation,
                           "arguments": list(args), "argv": list(FixedAdb.plan_without_adb_lookup(serial, operation, args)),
                           "timeout_seconds": TIMEOUT_SMALL, "output_limit_bytes": MAX_SMALL})
    return {"mode": "HOST_ONLY_DRY_RUN_NO_ADB", "target_enumeration": False,
            "root_operations": 0, "scope": EXPERIMENT, "operations": operations}


def _host_hash_jmcs(serial: str, output_dir: Path) -> tuple[str, int, str]:
    """One exact read-only pull, bounded locally, always removed after host hashing."""
    adb = shutil.which("adb")
    if not adb:
        return "", 127, "MISSING_EXECUTABLE"
    fd, raw_path = tempfile.mkstemp(prefix="jmcs-read-", suffix=".tmp", dir=output_dir)
    os.close(fd)
    path = Path(raw_path)
    os.chmod(path, 0o600)
    path.unlink()
    command = (adb, "-s", serial, "pull", "/system/bin/jmcs", str(path))
    try:
        with tempfile.TemporaryFile() as out, tempfile.TemporaryFile() as err:
            proc = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=out, stderr=err,
                                    close_fds=True)
            deadline = time.monotonic() + 20
            while proc.poll() is None:
                if path.exists() and path.stat().st_size > 16 * 1024 * 1024:
                    proc.kill(); proc.wait()
                    return "", 125, "OUTPUT_LIMIT"
                if (os.fstat(out.fileno()).st_size > MAX_SMALL
                        or os.fstat(err.fileno()).st_size > MAX_SMALL):
                    proc.kill(); proc.wait()
                    return "", 125, "OUTPUT_LIMIT"
                if time.monotonic() >= deadline:
                    proc.kill(); proc.wait()
                    return "", 124, "TIMEOUT"
                time.sleep(0.05)
            code = proc.returncode or 0
            out_size, err_size = os.fstat(out.fileno()).st_size, os.fstat(err.fileno()).st_size
            if out_size > MAX_SMALL or err_size > MAX_SMALL:
                return "", code, "OUTPUT_LIMIT"
            out.seek(0); stdout = out.read(MAX_SMALL)
            err.seek(0); stderr = err.read(MAX_SMALL)
            if code != 0:
                diagnostic = (stdout + b"\n" + stderr).decode("utf-8", "replace")
                lower = diagnostic.lower()
                if any(marker in lower for marker in (
                        "device offline", "device unauthorized", "unauthorized",
                        "no devices/emulators found", "error: closed", "failed to read from device")):
                    return "", code, "ADB_TRANSPORT_FAILURE"
                return "", code, classify_result(
                    diagnostic, exit_status=code)
            if not path.is_file() or path.stat().st_size == 0:
                return "", code, "EMPTY_OR_NOT_INITIALIZED"
            if path.stat().st_size > 16 * 1024 * 1024:
                return "", 125, "OUTPUT_LIMIT"
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            return digest, code, "SUCCESS"
    except FileNotFoundError:
        return "", 127, "MISSING_EXECUTABLE"
    finally:
        path.unlink(missing_ok=True)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True, help="exact already-authorized ADB serial; never enumerated or persisted")
    parser.add_argument("--output-root", type=Path, default=(
        Path.home() / "Library/Application Support/ClarityLink/CL-T111-CAR-TEST-29"))
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--dry-run", action="store_true", help="print fixed plan; no ADB lookup or target contact")
    mode.add_argument("--execute", action="store_true", help="start the fixed session after interactive owner scope and readiness YES")
    args = parser.parse_args(argv)
    if not re.fullmatch(r"[A-Za-z0-9._:-]{1,128}", args.serial) or args.serial.lower() == "auto":
        parser.error("--serial must be one exact non-auto ADB serial")
    if args.dry_run:
        print(json.dumps(dry_run(args.serial), indent=2, sort_keys=True))
        return 0
    if not (sys.stdin.isatty() and sys.stdout.isatty()):
        parser.error("--execute requires an interactive terminal for owner scope and readiness confirmation")
    try:
        reader = FixedAdb(args.serial, resolve_auto=False)
        collector = SessionCollector(reader, output_root=args.output_root,
                                     host_hash_pull=_host_hash_jmcs)
        status = collector.run()
        return 0 if status == "COLLECTED_REVIEW_REQUIRED" else 1
    except (OSError, SafetyStop, ValueError) as exc:
        print(f"Collector stopped before or during session: {type(exc).__name__}; details withheld.",
              file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
