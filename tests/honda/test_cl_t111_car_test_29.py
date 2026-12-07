from __future__ import annotations

import json
import hashlib
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools" / "honda-readonly-preflight"
sys.path.insert(0, str(TOOLS))
import cl_t111_car_test_29 as car_test  # noqa: E402
import diagnostic_results  # noqa: E402


SERIAL = "192.0.2.4:5555"
PROPERTIES = {
    **car_test.EXPECTED_PROPERTIES,
    "ro.build.display.id": "1.F1A2.45",
    "ro.build.id": "F1A2.45",
}
PS = b"USER PID PPID VSIZE RSS WCHAN PC NAME\nroot 42 1 100 80 ffffffff 0 S /system/bin/jmcs\n"
DISPLAY = b"jmcs ExternalDisplayOutService Navigation DisplayId Type110 Type111 accepted feature private-route-label\n"


class FakeReader:
    def __init__(self, *, overrides=None):
        self.serial = SERIAL
        self.records = []
        self.calls = []
        self.overrides = dict(overrides or {})

    def run(self, operation, *args, timeout, max_bytes):
        key = (operation, tuple(args))
        self.calls.append((operation, tuple(args), timeout, max_bytes))
        value = self.overrides.get(key)
        if isinstance(value, list):
            value = value.pop(0) if value else None
        if value is None:
            if operation == "property":
                stdout = (PROPERTIES.get(args[0], "") + "\n").encode()
            elif operation == "id":
                stdout = b"uid=2000(shell) gid=2000(shell) groups=1003\n"
            elif operation == "hash-jmcs":
                stdout = (car_test.RECEIVER_SHA256 + "  /system/bin/jmcs\n").encode()
            elif operation == "ps":
                stdout = PS
            elif operation == "dumpsys":
                stdout = DISPLAY
            elif operation == "logcat":
                stdout = b""
            else:
                stdout = b""
            code, stderr, status = 0, b"", "success"
        else:
            code, stdout, stderr, status = value
        self.records.append({"operation": operation, "result": status, "started_utc": "fixture"})
        assert len(stdout) + len(stderr) <= max_bytes
        assert timeout > 0
        return code, stdout, stderr


def ready_answers(*, ready="YES", restored="RESTORED"):
    return iter(["YES", ready, "CONNECTED", "DISCONNECTED", restored])


def run_session(tmp_path, reader=None, *, answers=None, host_hash_pull=None):
    output = []
    answer_iter = answers if answers is not None else ready_answers()
    collector = car_test.SessionCollector(
        reader or FakeReader(), output_root=tmp_path / "private", input_fn=lambda _: next(answer_iter),
        output_fn=output.append, host_hash_pull=host_hash_pull)
    status = collector.run()
    path = next((tmp_path / "private").glob("*/capture.json"))
    return status, json.loads(path.read_text()), path, collector, output


def test_host_only_dry_run_has_fixed_legacy_commands_and_no_probe(monkeypatch, capsys):
    def forbidden(*_args, **_kwargs):
        raise AssertionError("dry run performed host/device execution")
    monkeypatch.setattr(car_test.subprocess, "Popen", forbidden)
    monkeypatch.setattr(car_test.shutil, "which", forbidden)
    report = car_test.dry_run(SERIAL)
    assert report["mode"] == "HOST_ONLY_DRY_RUN_NO_ADB"
    assert report["target_enumeration"] is False and report["root_operations"] == 0
    assert all("shell" in row["argv"] and "exec-out" not in row["argv"]
               for row in report["operations"])
    assert not any("su" in row["argv"] for row in report["operations"])
    assert car_test.main(["--serial", SERIAL, "--dry-run"]) == 0
    assert '"mode": "HOST_ONLY_DRY_RUN_NO_ADB"' in capsys.readouterr().out


def test_incorrect_target_stops_before_diagnostics_and_writes_private_record(tmp_path):
    reader = FakeReader(overrides={
        ("property", ("ro.build.version.release",)): (0, b"9.9\n", b"", "success"),
    })
    status, capture, path, _collector, _output = run_session(tmp_path, reader)
    assert status == "IDENTITY_STOP"
    assert len(reader.calls) == 1
    assert capture["session_status"] == "IDENTITY_STOP"
    assert path.stat().st_mode & 0o777 == 0o600
    assert path.parent.stat().st_mode & 0o777 == 0o700
    assert SERIAL not in path.read_text()


@pytest.mark.parametrize(("status_name", "code", "stdout", "expected"), [
    ("command_unavailable", 127, b"/system/bin/sh: logcat: not found\n", "MISSING_EXECUTABLE"),
    ("permission_denied", 0, b"Permission denied\n", "PERMISSION_DENIED"),
    ("timeout", 124, b"", "TIMEOUT"),
    ("output_limit", 125, b"", "OUTPUT_LIMIT"),
    ("transport_failure", 1, b"", "ADB_TRANSPORT_FAILURE"),
])
def test_diagnostic_classification_and_stop_or_no_retry(tmp_path, status_name, code, stdout, expected):
    reader = FakeReader(overrides={
        ("logcat", ()): (code, stdout, b"", status_name),
    })
    status, capture, _path, _collector, _output = run_session(tmp_path, reader)
    rows = [row for row in capture["results"] if row["operation"] == "logcat"]
    assert rows[0]["classification"] == expected
    if expected in {"TIMEOUT", "OUTPUT_LIMIT", "ADB_TRANSPORT_FAILURE"}:
        assert status == "SAFE_ABORT"
        assert sum(1 for call in reader.calls if call[:2] == ("logcat", ())) == 1
    else:
        assert status == "COLLECTED_REVIEW_REQUIRED"
        assert rows[1]["classification"] == "NOT_RETRIED_PRIOR_DENIAL"
        assert rows[2]["classification"] == "NOT_RETRIED_PRIOR_DENIAL"
        assert sum(1 for call in reader.calls if call[:2] == ("logcat", ())) == 1


def test_connected_observations_restoration_and_analyzer_integration(tmp_path):
    reader = FakeReader()
    answers = iter(["YES", "YES", "CONNECTED", "DISCONNECTED", "RESTORED"])
    status, capture, path, _collector, _output = run_session(tmp_path, reader, answers=answers)
    assert status == "COLLECTED_REVIEW_REQUIRED"
    assert capture["connection_phases"]["restoration"]["owner_factory_restoration"] == "confirmed"
    assert capture["connection_phases"]["target_identity"]["receiver_artifact_match"] is True
    assert capture["connection_phases"]["target_identity"]["software_build_match"] is True
    assert capture["connection_phases"]["target_identity"]["installed_analysis_artifact_applicable"] is True
    assert capture["root_used"] is False
    assert capture["pid_lifecycle"]["snapshots"]["connected"]["pid"] == 42
    connected_display = next(row for row in capture["results"]
                             if row["phase"] == "connected" and row["operation"] == "dumpsys"
                             and row["arguments"] == ["activity", "services"])
    assert connected_display["same_line_marker_cooccurrence"]["externaldisplay+navigation"] == 1
    raw_text = path.read_text()
    assert b"private-route-label" not in path.read_bytes()
    report = diagnostic_results.summarize_capture(capture)
    assert report["receiver_artifact_match"] is True
    assert all("stdout" not in row and "stderr" not in row for row in report["results"])
    assert "I/SomePrivate" not in raw_text
    analysis_path = path.parent / "analysis.json"
    assert diagnostic_results.main([str(path), "--output", str(analysis_path)]) == 0
    assert analysis_path.stat().st_mode & 0o777 == 0o600
    analysis = json.loads(analysis_path.read_text())
    assert analysis["session_status"] == "COLLECTED_REVIEW_REQUIRED"
    assert all("stdout" not in row for row in analysis["results"])


def test_restoration_failure_is_not_reported_as_pass(tmp_path):
    status, capture, _path, _collector, _output = run_session(
        tmp_path, answers=iter(["YES", "YES", "CONNECTED", "DISCONNECTED", "STOP"]))
    assert status == "RESTORATION_UNCONFIRMED"
    assert capture["session_status"] == "RESTORATION_UNCONFIRMED"
    assert "owner_factory_restoration" not in capture["connection_phases"]["restoration"]


def test_readiness_gate_prevents_all_target_commands(tmp_path):
    reader = FakeReader()
    status, capture, _path, _collector, _output = run_session(
        tmp_path, reader, answers=iter(["YES", "NOT YET"]))
    assert status == "NOT_READY"
    assert reader.calls == []
    assert capture["session_status"] == "NOT_READY"


@pytest.mark.parametrize("operation", ["property", "hash-jmcs"])
def test_identity_timeout_or_disconnect_aborts_before_diagnostic_phases(tmp_path, operation):
    key = (operation, ("ro.build.display.id",) if operation == "property" else ())
    reader = FakeReader(overrides={key: (124, b"", b"", "timeout")})
    answers = iter(["YES", "YES"])
    status, capture, _path, _collector, _output = run_session(tmp_path, reader, answers=answers)
    assert status == "IDENTITY_STOP"
    assert capture["session_status"] == "IDENTITY_STOP"
    assert not any(row["phase"] in {"baseline", "connected", "restoration"}
                   for row in capture["results"])
    assert sum(1 for call in reader.calls if call[:2] == key) == 1


def test_disconnect_during_connected_collection_stops_without_restoration_commands(tmp_path):
    reader = FakeReader(overrides={
        ("logcat", ()): [
            (0, b"baseline log\n", b"", "success"),
            (1, b"", b"device offline\n", "transport_failure"),
        ],
    })
    answers = iter(["YES", "YES", "CONNECTED"])
    status, capture, _path, _collector, _output = run_session(tmp_path, reader, answers=answers)
    assert status == "SAFE_ABORT"
    assert capture["session_status"] == "SAFE_ABORT"
    assert not any(row["phase"] == "restoration" for row in capture["results"])
    assert sum(1 for call in reader.calls if call[:2] == ("logcat", ())) == 2


def test_host_hash_fallback_is_fixed_and_ephemeral(tmp_path, monkeypatch):
    reader = FakeReader(overrides={
        ("hash-jmcs", ()): (127, b"/system/bin/sh: /system/xbin/busybox: not found\n", b"", "command_unavailable"),
    })
    observed = {}
    def pull(serial, path):
        observed["serial"] = serial
        observed["path"] = path
        return car_test.RECEIVER_SHA256, 0, "SUCCESS"
    status, capture, _capture_path, _collector, _output = run_session(
        tmp_path, reader, answers=iter(["YES", "YES", "CONNECTED", "DISCONNECTED", "RESTORED"]),
        host_hash_pull=pull)
    assert status == "COLLECTED_REVIEW_REQUIRED"
    assert observed["serial"] == SERIAL
    assert observed["path"].is_dir()
    assert any(row["operation"] == "fixed_adb_pull_jmcs_then_host_sha256" and
               row["jmcs_hash_match"] for row in capture["results"])


def test_real_host_hash_helper_uses_only_fixed_path_and_deletes_download(tmp_path, monkeypatch):
    payload = b"synthetic nonsecret jmcs executable fixture"
    seen = {}
    class CompleteProcess:
        returncode = 0
        def poll(self):
            return 0
        def wait(self, *args, **kwargs):
            return 0
    def fake_popen(argv, **kwargs):
        seen["argv"] = argv
        Path(argv[-1]).write_bytes(payload)
        return CompleteProcess()
    monkeypatch.setattr(car_test.shutil, "which", lambda _name: "/fake/adb")
    monkeypatch.setattr(car_test.subprocess, "Popen", fake_popen)
    digest, code, classification = car_test._host_hash_jmcs(SERIAL, tmp_path)
    assert code == 0 and classification == "SUCCESS"
    assert digest == hashlib.sha256(payload).hexdigest()
    assert list(seen["argv"][:5]) == ["/fake/adb", "-s", SERIAL, "pull", "/system/bin/jmcs"]
    assert not Path(seen["argv"][-1]).exists()


def test_host_hash_helper_enforces_transfer_cap_and_timeout(tmp_path, monkeypatch):
    class CompleteProcess:
        returncode = 0
        def poll(self):
            return 0
        def wait(self, *args, **kwargs):
            return 0
    monkeypatch.setattr(car_test.shutil, "which", lambda _name: "/fake/adb")
    def too_large(argv, **kwargs):
        Path(argv[-1]).write_bytes(b"x" * (16 * 1024 * 1024 + 1))
        return CompleteProcess()
    monkeypatch.setattr(car_test.subprocess, "Popen", too_large)
    digest, code, classification = car_test._host_hash_jmcs(SERIAL, tmp_path)
    assert digest == "" and code == 125 and classification == "OUTPUT_LIMIT"
    class HangingProcess:
        returncode = None
        def poll(self):
            return None
        def kill(self):
            self.returncode = -9
        def wait(self, *args, **kwargs):
            return self.returncode
    monkeypatch.setattr(car_test.subprocess, "Popen", lambda *_args, **_kwargs: HangingProcess())
    clock = iter([0, 21])
    monkeypatch.setattr(car_test.time, "monotonic", lambda: next(clock))
    monkeypatch.setattr(car_test.time, "sleep", lambda _seconds: None)
    digest, code, classification = car_test._host_hash_jmcs(SERIAL, tmp_path)
    assert digest == "" and code == 124 and classification == "TIMEOUT"
    assert not list(tmp_path.glob("jmcs-read-*.tmp"))


@pytest.mark.parametrize(("message", "expected"), [
    (b"failed to copy /system/bin/jmcs: Permission denied", "PERMISSION_DENIED"),
    (b"remote object '/system/bin/jmcs' does not exist", "TARGET_PATH_UNAVAILABLE"),
])
def test_host_hash_helper_classifies_failed_read_without_saving_diagnostic_text(
        tmp_path, monkeypatch, message, expected):
    class FailedProcess:
        returncode = 1
        def poll(self):
            return 1
    def failed_popen(_argv, *, stdout, stderr, **_kwargs):
        stderr.write(message)
        return FailedProcess()
    monkeypatch.setattr(car_test.shutil, "which", lambda _name: "/fake/adb")
    monkeypatch.setattr(car_test.subprocess, "Popen", failed_popen)
    digest, code, classification = car_test._host_hash_jmcs(SERIAL, tmp_path)
    assert digest == "" and code == 1 and classification == expected
    assert not list(tmp_path.iterdir())


def test_nonzero_remote_exit_is_preserved_and_analyzed(tmp_path):
    reader = FakeReader(overrides={
        ("dumpsys", ("window",)): (7, b"", b"", "other_command_failure"),
    })
    status, capture, _path, _collector, _output = run_session(
        tmp_path, reader, answers=iter(["YES", "YES", "CONNECTED", "DISCONNECTED", "RESTORED"]))
    row = next(row for row in capture["results"]
               if row["phase"] == "baseline" and row["operation"] == "dumpsys"
               and row["arguments"] == ["window"])
    assert status == "COLLECTED_REVIEW_REQUIRED"
    assert row["exit_status"] == 7
    assert row["classification"] == "REMOTE_COMMAND_EXIT_NONZERO"
