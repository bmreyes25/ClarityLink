#!/usr/bin/env python3
"""Summarises a head-unit capture from eval/bug_capture.sh (issue #234).

    python3 eval/analyze_capture.py <capture-dir> [--top N]

Reads procstat.txt (CPU counters of every process every ~5 s), threads.txt (per-thread
counters of jmcs, externaldisplay, mediaserver and surfaceflinger every ~15 s) and the
hook and module logs. CPU is reported in % of one core (the Tegra 3 has four, so 400 %
is the whole SoC), assuming the kernel's USER_HZ of 100. Prints:
  * whole-run CPU by process;
  * a timeline with the busiest processes per sample and the module/hook events in between;
  * the busiest threads of the traced processes.
"""
import argparse
import collections
import datetime
import os
import re
from typing import Dict, List, Tuple

USER_HZ = 100
STAT_LINE = re.compile(r"^(\d+) (\(.*\)) (\d+) (\d+)$")
THREAD_LINE = re.compile(r"^(\d+) (\d+) (\(.*\)) (\d+) (\d+)$")
EVENT_LINE = re.compile(r"^(\d{13}) (.*)$")
EVENT_WORDS = ("camera", "carplay screen", "decoder started", "session ended", "pausing", "skipped",
               "mc_unix connected", "viewer slow", "stream111 client", "DECRYPT", "conserve")

Sample = Tuple[int, Dict[str, Tuple[str, int]]]


def read_blocks(path: str, line_re) -> List[Tuple[int, List[tuple]]]:
    """Splits a '== <epoch s>' delimited file into (time, parsed lines) blocks."""
    blocks: List[Tuple[int, List[tuple]]] = []
    if not os.path.exists(path):
        return blocks
    with open(path, errors="replace") as f:
        for raw in f:
            line = raw.rstrip("\n")
            if line.startswith("== "):
                stamp = line[3:].split()[0]
                if stamp.isdigit():
                    blocks.append((int(stamp), []))
                continue
            m = line_re.match(line)
            if m and blocks:
                blocks[-1][1].append(m.groups())
    return blocks


def process_samples(capture: str) -> List[Sample]:
    samples = []
    for t, rows in read_blocks(os.path.join(capture, "procstat.txt"), STAT_LINE):
        samples.append((t, {pid: (name, int(u) + int(s)) for pid, name, u, s in rows}))
    return samples


def deltas(samples: List[Sample]) -> List[Tuple[int, float, Dict[str, float]]]:
    """Per interval: (end time, seconds, {process name: % of one core})."""
    out = []
    for (t0, a), (t1, b) in zip(samples, samples[1:]):
        secs = t1 - t0
        if secs <= 0:
            continue
        usage: Dict[str, float] = collections.defaultdict(float)
        for pid, (name, ticks) in b.items():
            before = a.get(pid)
            if before and before[0] == name and ticks >= before[1]:
                usage[name] += (ticks - before[1]) * 100.0 / (USER_HZ * secs)
        out.append((t1, secs, dict(usage)))
    return out


def events(capture: str) -> List[Tuple[float, str]]:
    found = []
    for name in ("cluster111.log", "cp_p2.log"):
        path = os.path.join(capture, name)
        if not os.path.exists(path):
            continue
        with open(path, errors="replace") as f:
            for raw in f:
                m = EVENT_LINE.match(raw.strip())
                if m and any(w in m.group(2) for w in EVENT_WORDS):
                    found.append((int(m.group(1)) / 1000.0, m.group(2)[:110]))
    return sorted(found)


def busiest_threads(capture: str, top: int) -> List[Tuple[float, str]]:
    blocks = read_blocks(os.path.join(capture, "threads.txt"), THREAD_LINE)
    total: Dict[str, float] = collections.defaultdict(float)
    span = 0
    for (t0, a), (t1, b) in zip(blocks, blocks[1:]):
        before = {(p, tid): (n, int(u) + int(s)) for p, tid, n, u, s in a}
        span += t1 - t0
        for p, tid, n, u, s in b:
            prev = before.get((p, tid))
            if prev and prev[0] == n:
                total["%s %s" % (p, n)] += max(0, int(u) + int(s) - prev[1])
    if span <= 0:
        return []
    ranked = sorted(total.items(), key=lambda kv: -kv[1])[:top]
    return [(ticks * 100.0 / (USER_HZ * span), name) for name, ticks in ranked]


def clock(t: float) -> str:
    return datetime.datetime.fromtimestamp(t).strftime("%H:%M:%S")


def report(capture: str, top: int) -> str:
    lines = []
    intervals = deltas(process_samples(capture))
    if not intervals:
        return "no procstat samples in %s" % capture
    whole: Dict[str, float] = collections.defaultdict(float)
    span = sum(secs for _, secs, _ in intervals)
    for _, secs, usage in intervals:
        for name, pct in usage.items():
            whole[name] += pct * secs
    lines.append("== CPU by process over %d s (%% of one core; 400 %% = all four)" % span)
    for name, weighted in sorted(whole.items(), key=lambda kv: -kv[1])[:top]:
        lines.append("  %6.1f %%  %s" % (weighted / span, name))
    lines.append("== timeline (total and busiest processes per sample, with events)")
    start = intervals[0][0] - intervals[0][1]
    evs = [e for e in events(capture) if e[0] >= start]  # logs keep older sessions too
    for end, secs, usage in intervals:
        while evs and evs[0][0] <= end:
            t, msg = evs.pop(0)
            lines.append("  %s    * %s" % (clock(t), msg))
        busiest = sorted(usage.items(), key=lambda kv: -kv[1])[:3]
        lines.append("  %s %5.0f %%  %s" % (clock(end), sum(usage.values()),
                                            ", ".join("%s %.0f" % (n, p) for n, p in busiest)))
    for t, msg in evs:
        lines.append("  %s    * %s" % (clock(t), msg))
    lines.append("== busiest threads (jmcs, externaldisplay, mediaserver, surfaceflinger, phonecoordination)")
    for pct, name in busiest_threads(capture, top):
        lines.append("  %6.1f %%  %s" % (pct, name))
    return "\n".join(lines)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("capture")
    ap.add_argument("--top", type=int, default=12)
    a = ap.parse_args()
    print(report(a.capture, a.top))


if __name__ == "__main__":
    main()
