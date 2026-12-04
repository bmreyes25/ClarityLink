"""Offline classification of saved diagnostic results; never contacts ADB."""

from __future__ import annotations

import argparse
import json
import os
import re
from pathlib import Path

from parsers import validate_diagnostic_log_summary


RULES = (
    ("TARGET_PATH_UNAVAILABLE", re.compile(r"no such file or directory|remote object .* does not exist|path .* does not exist", re.I)),
    ("SELINUX_DENIAL", re.compile(r"\bavc:\s*denied\b|\bselinux(?: is)? (?:denying|denied)\b", re.I)),
    ("UNSUPPORTED_KERNEL_FUNCTIONALITY", re.compile(r"function not implemented|not implemented|errno\s*[=:]?\s*38|en o sys", re.I)),
    ("DIAGNOSTIC_INTERFACE_MISSING", re.compile(r"can't find service|cannot find service|service not found|no such service|diagnostic interface unavailable", re.I)),
    ("PROCESS_NOT_INITIALIZED", re.compile(r"not initialized|not yet initialized|receiver is not running|process not started", re.I)),
    ("UNSUPPORTED_COMMAND_SYNTAX", re.compile(r"unknown option|invalid option|usage:|syntax error|incompatible option", re.I)),
    ("VENDOR_ACCESS_RESTRICTION", re.compile(r"vendor access denied|vendor restriction|vendor policy denied", re.I)),
    ("FILESYSTEM_RESTRICTION", re.compile(r"read-only file system|filesystem restriction|filesystem is restricted", re.I)),
    ("PERMISSION_DENIED", re.compile(r"permission denied|operation not permitted", re.I)),
    ("MISSING_EXECUTABLE", re.compile(r"(?:^|\n)(?:/system/bin/)?(?:sh|mksh):\s*[^\n]*:\s*not found(?:\s|$)", re.I)),
)


def classify_result(stdout: str = "", stderr: str = "", *, timed_out: bool = False,
                    output_limited: bool = False, host_status: str = "SUCCESS",
                    exit_status: int | None = None) -> str:
    if timed_out:
        return "TIMEOUT"
    if output_limited:
        return "OUTPUT_LIMIT"
    known_statuses = {
        "TIMEOUT": "TIMEOUT",
        "OUTPUT_LIMIT": "OUTPUT_LIMIT",
        "SESSION_OUTPUT_LIMIT": "OUTPUT_LIMIT",
        "COMMAND_UNAVAILABLE": "MISSING_EXECUTABLE",
        "PERMISSION_DENIED": "PERMISSION_DENIED",
        "ADB_TRANSPORT_FAILURE": "ADB_TRANSPORT_FAILURE",
        "TRANSPORT_FAILURE": "ADB_TRANSPORT_FAILURE",
        "OTHER_COMMAND_FAILURE": "REMOTE_COMMAND_FAILURE",
        "PROCESS_IDENTITY_CHANGE": "PROCESS_IDENTITY_CHANGE",
        "UNSUPPORTED_KERNEL_FUNCTIONALITY": "UNSUPPORTED_KERNEL_FUNCTIONALITY",
        "UNSUPPORTED_COMMAND_SYNTAX": "UNSUPPORTED_COMMAND_SYNTAX",
        "DIAGNOSTIC_INTERFACE_MISSING": "DIAGNOSTIC_INTERFACE_MISSING",
        "VENDOR_ACCESS_RESTRICTION": "VENDOR_ACCESS_RESTRICTION",
        "FILESYSTEM_RESTRICTION": "FILESYSTEM_RESTRICTION",
        "SELINUX_DENIAL": "SELINUX_DENIAL",
        "TARGET_PATH_UNAVAILABLE": "TARGET_PATH_UNAVAILABLE",
    }
    if host_status in known_statuses:
        return known_statuses[host_status]
    text = f"{stderr}\n{stdout}"
    for name, pattern in RULES:
        if pattern.search(text):
            return name
    if exit_status not in (None, 0):
        return "REMOTE_COMMAND_EXIT_NONZERO"
    if not stdout.strip() and not stderr.strip():
        return "EMPTY_OR_NOT_INITIALIZED"
    return "SUCCESS_OR_UNRECOGNIZED_TARGET_OUTPUT"


def analyze_records(records: list[dict]) -> dict:
    """Classify records with operation labels and text; omit raw output in report."""
    rows = []
    for index, row in enumerate(records):
        if not isinstance(row, dict):
            raise ValueError(f"record {index} is not an object")
        operation = row.get("operation")
        if not isinstance(operation, str) or not operation or len(operation) > 100:
            raise ValueError(f"record {index} has invalid operation")
        stdout, stderr = row.get("stdout", ""), row.get("stderr", "")
        if not isinstance(stdout, str) or not isinstance(stderr, str):
            raise ValueError(f"record {index} output fields must be text")
        if len(stdout.encode()) + len(stderr.encode()) > 1_000_000:
            raise ValueError(f"record {index} exceeds 1 MB input limit")
        status = row.get("host_status", "SUCCESS")
        if not isinstance(status, str):
            raise ValueError(f"record {index} has invalid host_status")
        rows.append({"operation": operation, "classification": classify_result(
            stdout, stderr, timed_out=row.get("timed_out") is True,
            output_limited=row.get("output_limited") is True, host_status=status,
            exit_status=row.get("exit_status") if isinstance(row.get("exit_status"), int) else None)})
    return {"schema": "claritylink-diagnostic-classification-v1", "results": rows}


def summarize_capture(capture: dict) -> dict:
    """Create a safe owner report from a CL-T111-CAR-TEST-29 capture."""
    if capture.get("schema") != "claritylink-car-test-29-capture-v1":
        raise ValueError("unsupported capture schema")
    if capture.get("experiment") != "CL-T111-CAR-TEST-29":
        raise ValueError("capture experiment does not match")
    statuses = {"INCOMPLETE", "NOT_AUTHORIZED", "NOT_READY", "IDENTITY_STOP",
                "SAFE_ABORT", "RESTORATION_UNCONFIRMED", "COLLECTED_REVIEW_REQUIRED"}
    if not isinstance(capture.get("session_status"), str) or capture["session_status"] not in statuses:
        raise ValueError("capture has an unknown session status")
    if not isinstance(capture.get("root_used"), bool):
        raise ValueError("capture root_used must be boolean")
    rows = capture.get("results")
    if not isinstance(rows, list):
        raise ValueError("capture results must be a list")
    safe_rows = []
    phases = {"identity", "baseline", "connected", "restoration"}
    operations = {"property", "id", "hash-jmcs", "fixed_adb_pull_jmcs_then_host_sha256",
                  "ps", "logcat", "dumpsys"}
    classifications = {
        "SUCCESS", "SUCCESS_OR_UNRECOGNIZED_TARGET_OUTPUT", "EMPTY_OR_NOT_INITIALIZED",
        "MISSING_EXECUTABLE", "UNSUPPORTED_COMMAND_SYNTAX", "DIAGNOSTIC_INTERFACE_MISSING",
        "PROCESS_NOT_INITIALIZED", "PERMISSION_DENIED", "UNSUPPORTED_KERNEL_FUNCTIONALITY",
        "VENDOR_ACCESS_RESTRICTION", "FILESYSTEM_RESTRICTION", "SELINUX_DENIAL",
        "ADB_TRANSPORT_FAILURE", "TIMEOUT", "OUTPUT_LIMIT", "SESSION_OUTPUT_LIMIT",
        "PROCESS_IDENTITY_CHANGE", "REMOTE_COMMAND_FAILURE", "REMOTE_COMMAND_EXIT_NONZERO",
        "TARGET_PATH_UNAVAILABLE", "NOT_RETRIED_PRIOR_DENIAL", "IDENTITY_MISMATCH",
        "UNEXPECTED_PRIVILEGE_OR_IDENTITY",
    }
    marker_names = {"jmcs", "carplayservice", "externaldisplay", "navigation",
                    "displayid", "display 1", "surfaceflinger", "type110", "type111",
                    "accepted feature", "capability", "started service", "connection"}
    pair_labels = ("jmcs", "carplayservice", "externaldisplay", "navigation",
                   "type110", "type111", "displayid", "accepted feature")
    valid_pairs = {f"{left}+{right}" for i, left in enumerate(pair_labels)
                   for right in pair_labels[i + 1:]}

    def bounded_counts(value: object, allowed: set[str]) -> dict[str, int]:
        if not isinstance(value, dict):
            raise ValueError("capture marker counts must be an object")
        safe: dict[str, int] = {}
        for key, count in value.items():
            if key not in allowed or not isinstance(count, int) or isinstance(count, bool) \
                    or not 0 <= count <= 1_048_576:
                raise ValueError("capture marker counts contain an invalid value")
            safe[key] = count
        return safe

    for index, row in enumerate(rows):
        if not isinstance(row, dict):
            raise ValueError(f"capture result {index} is not an object")
        operation, phase, classification = (row.get("operation"), row.get("phase"),
                                            row.get("classification"))
        if (not isinstance(phase, str) or not isinstance(operation, str)
                or not isinstance(classification, str)
                or phase not in phases or operation not in operations
                or classification not in classifications):
            raise ValueError(f"capture result {index} has an unknown fixed-profile field")
        arguments = row.get("arguments", [])
        allowed_arguments = {
            "property": {"ro.build.version.release", "ro.build.version.sdk", "ro.product.model",
                         "ro.product.device", "ro.product.board", "ro.hardware",
                         "ro.build.display.id", "ro.build.id"},
            "dumpsys": {"window", "activity services"},
            "fixed_adb_pull_jmcs_then_host_sha256": {"/system/bin/jmcs"},
        }
        if not isinstance(arguments, list) or not all(isinstance(arg, str) for arg in arguments):
            raise ValueError(f"capture result {index} has invalid arguments")
        if operation == "property":
            valid_arguments = len(arguments) == 1 and arguments[0] in allowed_arguments[operation]
        elif operation == "dumpsys":
            valid_arguments = arguments in (["window"], ["activity", "services"])
        elif operation == "fixed_adb_pull_jmcs_then_host_sha256":
            valid_arguments = arguments == ["/system/bin/jmcs"]
        else:
            valid_arguments = arguments == []
        if not valid_arguments:
            raise ValueError(f"capture result {index} is outside the fixed operation scope")
        safe = {"phase": phase, "operation": operation, "arguments": arguments,
                "classification": classification}
        exit_status = row.get("exit_status")
        if exit_status is not None:
            if not isinstance(exit_status, int) or isinstance(exit_status, bool) or not -255 <= exit_status <= 255:
                raise ValueError("capture exit status is invalid")
            safe["exit_status"] = exit_status
        for field, limit in (("stdout_bytes", 1_048_576), ("stderr_bytes", 1_048_576)):
            value = row.get(field)
            if value is not None:
                if not isinstance(value, int) or isinstance(value, bool) or not 0 <= value <= limit:
                    raise ValueError(f"capture {field} is outside its bound")
                safe[field] = value
        for field in ("stdout_sha256", "stderr_sha256", "jmcs_sha256"):
            value = row.get(field)
            if value is not None:
                if not isinstance(value, str) or not re.fullmatch(r"[0-9a-f]{64}", value):
                    raise ValueError(f"capture {field} is invalid")
                safe[field] = value
        for field in ("jmcs_hash_match",):
            if field in row:
                if not isinstance(row[field], bool):
                    raise ValueError(f"capture {field} must be boolean")
                safe[field] = row[field]
        for field in ("jmcs_process_count", "jmcs_pid"):
            if field in row:
                value = row[field]
                maximum = 100_000 if field == "jmcs_process_count" else 2_147_483_647
                if value is not None and (not isinstance(value, int) or isinstance(value, bool)
                                          or not 0 <= value <= maximum):
                    raise ValueError(f"capture {field} is invalid")
                safe[field] = value
        if "diagnostic_summary" in row:
            safe["diagnostic_summary"] = validate_diagnostic_log_summary(row["diagnostic_summary"])
        if "marker_counts" in row:
            safe["marker_counts"] = bounded_counts(row["marker_counts"], marker_names)
        if "same_line_marker_cooccurrence" in row:
            safe["same_line_marker_cooccurrence"] = bounded_counts(
                row["same_line_marker_cooccurrence"], valid_pairs)
        # These texts are generated by the profile, not copied from a capture.
        if operation == "logcat":
            safe["interpretation_limit"] = (
                "log markers only; no marker establishes protocol negotiation or phone capability")
        elif operation == "dumpsys":
            safe["interpretation_limit"] = (
                "marker counts do not prove display ownership, accepted capability, or Type111 admission")
        safe_rows.append(safe)
    phases_raw = capture.get("connection_phases", {})
    identity = phases_raw.get("target_identity", {}) if isinstance(phases_raw, dict) else {}
    if not isinstance(identity, dict):
        raise ValueError("capture identity summary must be an object")
    identity_result = {}
    for field in ("software_build_match", "receiver_artifact_match",
                  "installed_analysis_artifact_applicable"):
        value = identity.get(field)
        if value is not None and not isinstance(value, bool):
            raise ValueError(f"capture {field} must be boolean or null")
        identity_result[field] = value
    pid_lifecycle = {"snapshots": {}}
    source_lifecycle = capture.get("pid_lifecycle", {})
    source_snapshots = source_lifecycle.get("snapshots", {}) if isinstance(source_lifecycle, dict) else {}
    for phase in ("baseline", "connected", "restoration"):
        source = source_snapshots.get(phase, {}) if isinstance(source_snapshots, dict) else {}
        count, pid = (source.get("count"), source.get("pid")) if isinstance(source, dict) else (None, None)
        if count is not None and (not isinstance(count, int) or isinstance(count, bool) or not 0 <= count <= 100_000):
            count = None
        if pid is not None and (not isinstance(pid, int) or isinstance(pid, bool) or not 0 < pid <= 2_147_483_647):
            pid = None
        pid_lifecycle["snapshots"][phase] = {"count": count, "pid": pid}
    pid_lifecycle["interpretation"] = (
        "PID/count changes are process-list observations only; they do not establish stream ownership or receiver lifecycle semantics")
    return {
        "schema": "claritylink-diagnostic-classification-v1",
        "experiment": "CL-T111-CAR-TEST-29",
        "session_status": capture.get("session_status"),
        **identity_result,
        "root_used": capture["root_used"],
        "pid_lifecycle": pid_lifecycle,
        "stop_reason_present": bool(capture.get("stop_reason")),
        "results": safe_rows,
        "limits": [
            "bounded logs and display markers do not prove accepted capability, Type111 admission, or authentication authority",
            "PID and service name co-occurrence is not proof of ownership or stream role",
        ],
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("records", type=Path, help="JSON array of already-collected results")
    parser.add_argument("--output", type=Path, help="write sanitized JSON report; stdout by default")
    args = parser.parse_args(argv)
    source = json.loads(args.records.read_text(encoding="utf-8"))
    if isinstance(source, list):
        analyzed = analyze_records(source)
    elif isinstance(source, dict):
        analyzed = summarize_capture(source)
    else:
        parser.error("input must be a JSON array or supported collector capture")
    report = json.dumps(analyzed, indent=2, sort_keys=True) + "\n"
    if args.output:
        fd = os.open(args.output, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as output:
            output.write(report)
    else:
        print(report, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
