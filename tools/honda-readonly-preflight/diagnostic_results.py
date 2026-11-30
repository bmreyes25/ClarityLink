"""Offline classification of saved diagnostic results; never contacts ADB."""

from __future__ import annotations

import argparse
import json
import os
import re
from pathlib import Path


RULES = (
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
                    output_limited: bool = False, host_status: str = "SUCCESS") -> str:
    if timed_out:
        return "TIMEOUT"
    if output_limited:
        return "OUTPUT_LIMIT"
    if host_status != "SUCCESS":
        return "ADB_TRANSPORT_FAILURE"
    text = f"{stderr}\n{stdout}"
    for name, pattern in RULES:
        if pattern.search(text):
            return name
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
            output_limited=row.get("output_limited") is True, host_status=status)})
    return {"schema": "claritylink-diagnostic-classification-v1", "results": rows}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("records", type=Path, help="JSON array of already-collected results")
    parser.add_argument("--output", type=Path, help="write sanitized JSON report; stdout by default")
    args = parser.parse_args(argv)
    records = json.loads(args.records.read_text(encoding="utf-8"))
    if not isinstance(records, list):
        parser.error("input must be a JSON array")
    report = json.dumps(analyze_records(records), indent=2, sort_keys=True) + "\n"
    if args.output:
        fd = os.open(args.output, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as output:
            output.write(report)
    else:
        print(report, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
