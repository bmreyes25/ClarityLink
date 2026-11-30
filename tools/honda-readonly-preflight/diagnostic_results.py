"""Offline classification of saved diagnostic results; never contacts ADB."""

from __future__ import annotations

import argparse
import json
import os
import re
from pathlib import Path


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
    rows = capture.get("results")
    if not isinstance(rows, list):
        raise ValueError("capture results must be a list")
    safe_rows = []
    for index, row in enumerate(rows):
        if not isinstance(row, dict):
            raise ValueError(f"capture result {index} is not an object")
        operation, phase, classification = (row.get("operation"), row.get("phase"),
                                            row.get("classification"))
        if not all(isinstance(value, str) and value for value in
                   (operation, phase, classification)):
            raise ValueError(f"capture result {index} has invalid summary fields")
        safe_rows.append({key: row[key] for key in (
            "phase", "operation", "arguments", "exit_status", "classification",
            "stdout_bytes", "stdout_sha256", "stderr_bytes", "stderr_sha256",
            "jmcs_sha256", "jmcs_hash_match", "jmcs_process_count", "jmcs_pid",
            "diagnostic_summary", "marker_counts", "same_line_marker_cooccurrence",
            "interpretation_limit") if key in row})
    identity = capture.get("connection_phases", {}).get("target_identity", {})
    return {
        "schema": "claritylink-diagnostic-classification-v1",
        "experiment": capture.get("experiment"),
        "session_status": capture.get("session_status"),
        "software_build_match": identity.get("software_build_match"),
        "receiver_artifact_match": identity.get("receiver_artifact_match"),
        "installed_analysis_artifact_applicable": identity.get("installed_analysis_artifact_applicable"),
        "root_used": capture.get("root_used"),
        "pid_lifecycle": capture.get("pid_lifecycle"),
        "stop_reason": capture.get("stop_reason"),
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
