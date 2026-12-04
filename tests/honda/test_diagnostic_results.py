import sys
import json
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "honda-readonly-preflight"))
import diagnostic_results as diagnostics  # noqa: E402


@pytest.mark.parametrize(("text", "expected"), [
    ("/system/bin/sh: logcat: not found", "MISSING_EXECUTABLE"),
    ("logcat: invalid option -- t", "UNSUPPORTED_COMMAND_SYNTAX"),
    ("Can't find service: display", "DIAGNOSTIC_INTERFACE_MISSING"),
    ("receiver is not running", "PROCESS_NOT_INITIALIZED"),
    ("Function not implemented", "UNSUPPORTED_KERNEL_FUNCTIONALITY"),
    ("Permission denied", "PERMISSION_DENIED"),
    ("vendor policy denied diagnostic", "VENDOR_ACCESS_RESTRICTION"),
    ("Read-only file system", "FILESYSTEM_RESTRICTION"),
    ('avc: denied { read } for path="/proc/42/maps"', "SELINUX_DENIAL"),
])
def test_failure_classification(text, expected):
    assert diagnostics.classify_result(text) == expected


def test_timeout_transport_and_empty_are_not_reported_as_success():
    assert diagnostics.classify_result(timed_out=True) == "TIMEOUT"
    assert diagnostics.classify_result(host_status="ADB_TRANSPORT_FAILURE") == "ADB_TRANSPORT_FAILURE"
    assert diagnostics.classify_result() == "EMPTY_OR_NOT_INITIALIZED"
    assert diagnostics.classify_result(exit_status=7) == "REMOTE_COMMAND_EXIT_NONZERO"
    assert diagnostics.classify_result(host_status="COMMAND_UNAVAILABLE") == "MISSING_EXECUTABLE"
    assert diagnostics.classify_result(host_status="PERMISSION_DENIED") == "PERMISSION_DENIED"


def test_report_is_sanitized_and_keeps_operation_specific_classification():
    result = diagnostics.analyze_records([
        {"operation": "dumpsys display", "stdout": "Can't find service: display"},
        {"operation": "id", "stdout": "uid=2000(shell) gid=2000(shell)"},
    ])
    assert result["results"] == [
        {"operation": "dumpsys display", "classification": "DIAGNOSTIC_INTERFACE_MISSING"},
        {"operation": "id", "classification": "SUCCESS_OR_UNRECOGNIZED_TARGET_OUTPUT"},
    ]
    assert "stdout" not in str(result)


def test_record_and_output_bounds_fail_closed():
    with pytest.raises(ValueError, match="invalid operation"):
        diagnostics.analyze_records([{"operation": "", "stdout": "x"}])
    with pytest.raises(ValueError, match="1 MB"):
        diagnostics.analyze_records([{"operation": "logcat", "stdout": "x" * 1_000_001}])


def test_cli_reads_fixture_and_creates_private_output(tmp_path):
    fixture = tmp_path / "fixture.json"
    fixture.write_text(json.dumps([{"operation": "dumpsys display",
                                    "stdout": "Can't find service: display"}]))
    report = tmp_path / "report.json"
    assert diagnostics.main([str(fixture), "--output", str(report)]) == 0
    assert report.stat().st_mode & 0o777 == 0o600
    assert json.loads(report.read_text())["results"][0]["classification"] == \
        "DIAGNOSTIC_INTERFACE_MISSING"


def test_capture_analyzer_preserves_safe_status_and_omits_raw_material():
    capture = {
        "schema": "claritylink-car-test-29-capture-v1", "experiment": "CL-T111-CAR-TEST-29",
        "session_status": "COLLECTED_REVIEW_REQUIRED", "root_used": False,
        "connection_phases": {"target_identity": {"installed_analysis_artifact_applicable": False}},
        "results": [{"phase": "baseline", "operation": "dumpsys", "arguments": ["window"],
                     "classification": "PERMISSION_DENIED", "exit_status": 0,
                     "stdout": "secret destination title", "stdout_sha256": "a" * 64}],
    }
    analyzed = diagnostics.summarize_capture(capture)
    assert analyzed["installed_analysis_artifact_applicable"] is False
    assert analyzed["results"][0]["exit_status"] == 0
    assert "secret destination title" not in str(analyzed)


def test_capture_analyzer_rejects_nested_text_smuggling():
    capture = {
        "schema": "claritylink-car-test-29-capture-v1", "experiment": "CL-T111-CAR-TEST-29",
        "session_status": "COLLECTED_REVIEW_REQUIRED", "root_used": False,
        "connection_phases": {}, "stop_reason": "private host path /Users/" + "alice/Documents/secret",
        "results": [{"phase": "connected", "operation": "dumpsys", "arguments": ["window"],
                     "classification": "SUCCESS_OR_UNRECOGNIZED_TARGET_OUTPUT",
                     "marker_counts": {"window title: private route name": 1}}],
    }
    with pytest.raises(ValueError, match="marker counts"):
        diagnostics.summarize_capture(capture)
    capture["results"][0].pop("marker_counts")
    report = diagnostics.summarize_capture(capture)
    assert "private host path" not in str(report)
    assert report["stop_reason_present"] is True
