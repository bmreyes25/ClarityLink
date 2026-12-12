"""Synthetic fixtures only."""
import json
import pytest

from tools import receiver_observer as observer


def run(tmp_path, *values):
    paths = []
    for i, value in enumerate(values):
        path = tmp_path / str(i)
        path.write_bytes(value.encode() if isinstance(value, str) else value)
        paths.append(path)
    return observer.replay(paths)


def test_process_and_order(tmp_path):
    snapshot = "Time: 2025-02-01T01:00:00+01:00\nUptime: 123.25\nPid: "
    result = run(tmp_path, snapshot + "47", "Pid: bad", "Pid: 47", "Pid: 83")
    assert result["rejected_sources"] == [1]
    rows = result["timeline"]
    assert [r["pid_changed"] for r in rows] == [None, False, True]
    assert rows[0]["utc"] == "2025-02-01T00:00:00+00:00"
    assert rows[0]["uptime_seconds"] == 123.25
    assert rows[-1]["utc"] is None


def test_display_snapshot(tmp_path):
    def screen(i):
        return f'mDisplayId={i}\nmBaseDisplayInfo=DisplayInfo{{"private", real 640 x 480, rest\n'
    a, b = screen(0), screen(1)
    result = run(tmp_path, a+b, b+a, b+b, a)
    assert result["rejected_sources"] == [2]
    assert [r["changed"] for r in result["timeline"]] == [None, False, True]
    assert "private" not in json.dumps(result)


def test_replay(tmp_path):
    log = "2025-01-02T08:00:00Z CarPlay connected\n2025-01-02T08:00:01Z External display update"
    phone = """# January 02, 2025 — synchronized evidence timeline
| PST | Event |
| 00:00:00.500 | fetches/proposes Session FeatureKey list | secret |"""
    header = '{"app_name":"CarPlay","timestamp":"2025-01-02 00:00:02.00 -0800","name":"secret"}'
    result = run(tmp_path, log, phone, header, log, "running")
    assert run(tmp_path, log, phone, header, log, "running") == result
    assert [row["kind"] for row in result["timeline"]] == [
        "connected", "feature_proposal", "av_update", "app_report", "running"]
    assert "secret" not in json.dumps(result)
    assert "receiver_display_array" in result["unavailable"]


def test_limits(tmp_path, monkeypatch):
    monkeypatch.setattr(observer, "MAX_EVENTS", 1)
    result = run(tmp_path, "", b"\xff", "running\nstopped", "Pid: 1\nPid: 2",
                 "Time: bad\nrunning", "a"*16385, "running", "Pid: 3")
    assert result["rejected_sources"] == [0, 1, 2, 3, 4, 5, 7]
    assert observer.replay([tmp_path, tmp_path/"missing"])["rejected_sources"] == [0, 1]
    with pytest.raises(ValueError):
        observer.replay(["missing"]*33)


def test_incomplete_snapshot_and_missing_fields(tmp_path):
    truncated = 'Logical Displays: size=2\nmDisplayId=0\nmBaseDisplayInfo=DisplayInfo{"", real 1 x 1,'
    result = run(tmp_path, truncated, "running")
    assert result["rejected_sources"] == [0]
    assert result["missing"] == ["process", "topology", "connection", "external_event", "uptime", "timestamp"]


def test_files_are_bounded(tmp_path, monkeypatch):
    monkeypatch.setattr(observer, "LIMIT", 8)
    result = run(tmp_path, "running\n ", "stopped")
    assert result["rejected_sources"] == [0]
    link = tmp_path / "link"
    link.symlink_to(tmp_path / "1")
    assert observer.replay([link])["rejected_sources"] == [0]


def test_loss_and_return_and_time_regression(tmp_path):
    one = 'mDisplayId=0\nmBaseDisplayInfo=DisplayInfo{"", real 640 x 480,'
    result = run(tmp_path, one, "Logical Displays: size=0", one)
    assert [r["changed"] for r in result["timeline"]] == [None, True, True]
    result = run(tmp_path, "Time: 2025-01-02T00:00:00Z\nPid: 1",
                 "Time: 2025-01-01T00:00:00Z\nPid: 2", "Pid: 1")
    assert result["rejected_sources"] == [1]
    assert result["timeline"][-1]["pid_changed"] is False


def test_archived_threadtime_stays_on_device_clock(tmp_path):
    prefix = "2025-01-02 01:02:03.456  12  23 I "
    body = [
        "ActivityManager: START u0 {cmp=example.carplay/.Main}",
        "ActivityManager: Start proc example.carplay for activity private",
        "ActivityManager: Killing 23:example.carplay/u0a10 remove task",
        "ExternalDisplayOutService: private",
        "ExternalDisplayTest: private",
        "ActivityManager: START u0 {cmp=example.carplayother/.Main}",
    ]
    result = run(tmp_path, "\n".join(prefix + line for line in body))
    rows = result["timeline"]
    assert [r["kind"] for r in rows] == [
        "app_launch_request", "app_process_start", "app_kill_request", "external_service_log"]
    assert [r["line"] for r in rows] == [1, 2, 3, 4]
    assert all(r["utc"] is None and r["device_local"] == "2025-01-02T01:02:03.456000"
               for r in rows)
    assert {"connection", "utc", "external_event"} <= set(result["missing"])
    assert "private" not in json.dumps(result)


def test_provenance_and_duplicate_at_capacity(tmp_path, monkeypatch):
    monkeypatch.setattr(observer, "MAX_EVENTS", 1)
    event = "2025-01-02T08:00:00Z CarPlay connected"
    report = run(tmp_path, "\n" + event, event)
    assert report["rejected_sources"] == []
    row, = report["timeline"]
    assert (row["source"], row["line"], row["classification"]) == (0, 2, "normalized")


def test_standalone_uptime_and_inference(tmp_path):
    result = run(tmp_path, "Uptime: 10.5", "Pid: 11", "Pid: 12")
    assert result["timeline"][0]["uptime_seconds"] == 10.5
    assert result["timeline"][1]["derived_fields"] == []
    assert result["timeline"][2]["derived_fields"] == ["pid_changed"]
