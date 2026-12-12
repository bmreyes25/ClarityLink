"""Replay ordered, local snapshots. No collection, device access or state files."""
from contextlib import closing
import argparse
import datetime as dt
import json
import os
import re
import stat

LIMIT = 16 << 20
MAX_EVENTS = 2048
EVENTS = {
    "CarPlay connected": "connected",
    "CarPlay disconnected": "disconnected",
    "Guidance callback": "guidance_callback",
    "Location update": "location_update",
    "External display update": "av_update",
}
PHONE = {
    "logs USB accessory attach": "usb_attach",
    "fetches/proposes Session FeatureKey list": "feature_proposal",
    "CarPlay ViewAreas: Disabled": "view_areas_disabled",
    "FailureType: Disconnected": "endpoint_disconnect",
}


def utc(value):
    if not isinstance(value, str) or not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}[T ][0-9:]{8}(?:\.[0-9]{1,6})? ?(?:Z|[+-][0-9]{2}:?[0-9]{2})", value):
        raise ValueError
    stamp = dt.datetime.fromisoformat(value.replace(" +", "+").replace(" -", "-"))
    if stamp.utcoffset() is None:
        raise ValueError
    return stamp.astimezone(dt.timezone.utc).isoformat()


# Archived year-prefixed Android threadtime has no offset. Retain its
# wall time separately from UTC. Never infer an offset from the host.
THREADTIME = re.compile(
    r"(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3,6}) +"
    r"\d+ +\d+ +[VDIWEF] +([\w.]+) *: *(.*)"
)
APP = r"(?:[a-zA-Z0-9_]+\.)+carplay"
ACTIVITY = {
    "app_launch_request": re.compile(r"START .*?\bcmp=" + APP + "/", re.I),
    "app_process_start": re.compile(r"Start proc " + APP + " for ", re.I),
    "app_kill_request": re.compile(r"Killing \d+:" + APP + "/", re.I),
}


def android_event(match):
    if match[2] == "ActivityManager":
        for kind, pattern in ACTIVITY.items():
            if pattern.match(match[3]):
                return kind
    elif match[2] == "ExternalDisplayOutService":
        return "external_service_log"
    return None


def parse(lines):
    expected = None
    events = {}
    pacific = False
    displays = []
    pid = uptime = stamp = day = display = None
    refs = {}
    for number, raw in enumerate(lines, 1):
        line = raw.strip()
        if not line:
            continue
        if match := THREADTIME.fullmatch(line):
            kind = android_event(match)
            if kind:
                local = dt.datetime.fromisoformat(match[1]).isoformat()
                events.setdefault((None, kind, "android", number), number)
                refs[number] = local
        elif line.startswith("# ") and "synchronized evidence timeline" in line:
            day = dt.datetime.strptime(line.split(" — ")[0][2:], "%B %d, %Y").date()
        elif day and line.startswith("| ") and "PST" in line:
            pacific = True
        elif day and pacific and line.startswith("| "):
            match = re.match(r"\| (\d\d:\d\d:\d\d\.\d+)\s*\|", line)
            if match:
                for token, kind in PHONE.items():
                    if token in line:
                        events.setdefault((utc(f"{day}T{match[1]}-08:00"), kind, "phone_summary", None), number)
        elif line.startswith("{") and '"app_name"' in line:
            header = json.loads(line)
            if header.get("app_name") == "CarPlay":
                events.setdefault((utc(header["timestamp"]), "app_report", "phone_header", None), number)
        elif line.startswith("Time: "):
            if stamp is not None or events:
                raise ValueError
            stamp = utc(line[6:])
        elif line.startswith("Pid:"):
            if pid is not None:
                raise ValueError
            refs["process"] = number
            pid = int(line[4:])
            if not 0 < pid < 2**31:
                raise ValueError
        elif line.startswith("Uptime:"):
            refs["uptime"] = number
            if uptime is not None or not re.fullmatch(r"Uptime: \d{1,10}(?:\.\d{1,6})?", line):
                raise ValueError
            uptime = float(line[7:])
        elif line in ("running", "stopped", "restarting"):
            events.setdefault((stamp, line, "service", None if stamp else number), number)
        elif line.startswith("Logical Displays: size="):
            if expected is not None:
                raise ValueError
            refs["display"] = number
            expected = int(line.split("=")[1])
        elif line.startswith("mDisplayId="):
            if display is not None or not re.fullmatch(r"mDisplayId=\d{1,4}", line):
                raise ValueError
            refs.setdefault("display", number)
            display = int(line.split("=")[1])
        elif display is not None and line.startswith("mBaseDisplayInfo="):
            size = re.search(r", real (\d{1,5}) x (\d{1,5}),", line)
            if not size or not int(size[1]) or not int(size[2]):
                raise ValueError
            if len(displays) >= 16 or any(d[0] == display for d in displays):
                raise ValueError
            displays.append((display, int(size[1]), int(size[2])))
            display = None
        else:
            parts = line.split(maxsplit=1)
            if len(parts) == 2 and parts[1] in EVENTS:
                events.setdefault((utc(parts[0]), EVENTS[parts[1]], "event", None), number)
        if len(events) > MAX_EVENTS:
            raise ValueError
    if expected is not None and expected != len(displays):
        raise ValueError
    if display is not None or not (events or displays or expected == 0 or pid or uptime is not None):
        raise ValueError
    topology = tuple(sorted(displays)) if displays or expected is not None else None
    return events, topology, pid, uptime, stamp, refs


def read_lines(path):
    if not stat.S_ISREG(os.lstat(path).st_mode):
        raise ValueError
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as stream:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_size > LIMIT:
            raise ValueError
        total = 0
        while chunk := stream.readline(16385):
            total += len(chunk)
            if len(chunk) > 16384 or total > LIMIT:
                raise ValueError
            yield chunk.decode("utf8")


def replay(paths):
    timeline, rejected, seen = [], [], set()
    latest = None
    last_pid = last_topology = None
    if not 1 <= len(paths) <= 32:
        raise ValueError("expected 1 to 32 snapshots")
    for index, path in enumerate(paths):
        try:
            with closing(read_lines(path)) as lines:
                events, topology, pid, uptime, stamp, refs = parse(lines)
        except (OSError, ValueError, OverflowError, KeyError, TypeError, AttributeError, RecursionError):
            rejected.append(index)
            continue
        if stamp and (pid or topology is not None) and latest and stamp < latest:
            rejected.append(index)
            continue
        fresh = [(time, kind, origin, line)
                 for (time, kind, origin, _), line in events.items()
                 if time is None or (time, kind, origin) not in seen]
        if len(timeline) + len(fresh) + bool(pid or uptime is not None) + (topology is not None) > MAX_EVENTS:
            rejected.append(index)
            continue
        if stamp and (pid or topology is not None):
            latest = stamp
        if pid:
            changed = None if last_pid is None else pid != last_pid
            timeline.append(dict(source=index, utc=stamp, kind="process",
                                 line=refs["process"], origin="snapshot",
                                 pid_changed=changed, uptime_seconds=uptime))
            last_pid = pid
        elif uptime is not None:
            timeline.append(dict(source=index, utc=stamp, kind="uptime",
                                 line=refs["uptime"], origin="snapshot", uptime_seconds=uptime))
        if topology is not None:
            timeline.append(dict(source=index, utc=stamp, kind="logical_displays",
                                 line=refs["display"], origin="snapshot", displays=topology, changed=None if last_topology is None
                                 else last_topology != topology))
            last_topology = topology
        for time, kind, origin, line in fresh:
            key = (time, kind, origin)
            seen.add(key)
            timeline.append(dict(source=index, utc=time, kind=kind, origin=origin, line=line))
            if origin == "android":
                timeline[-1]["device_local"] = refs[line]
    for row in timeline:
        row["classification"] = {
            "phone_summary": "summary",
            "event": "normalized",
        }.get(row["origin"], "observation")
        row["derived_fields"] = [key for key in ("changed", "pid_changed")
                                 if row.get(key) is not None]
    timeline.sort(key=lambda e: (e["utc"] is None, e["utc"]))
    observed = {row["kind"] for row in timeline}
    missing = [name for name, kinds in (
        ("process", {"process"}), ("topology", {"logical_displays"}),
        ("connection", {"connected", "disconnected"}),
        ("external_event", {"av_update", "guidance_callback", "location_update"}),
        ("service", {"running", "stopped", "restarting"}),
    ) if observed.isdisjoint(kinds)]
    if not any(row.get("uptime_seconds") is not None for row in timeline):
        missing.append("uptime")
    if not any(row["utc"] for row in timeline):
        missing.append("utc" if any("device_local" in row for row in timeline) else "timestamp")
    return dict(timeline=timeline, rejected_sources=rejected, missing=missing,
                unavailable=["receiver_display_array", "negotiated_safe_area",
                             "accepted_stream_types", "clock_alignment"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("files", nargs="+")
    files = cli.parse_args().files
    if len(files) > 32:
        cli.error("maximum 32 snapshots")
    result = replay(files)
    print(json.dumps(result, sort_keys=True))
    raise SystemExit(int(bool(result["rejected_sources"])))
