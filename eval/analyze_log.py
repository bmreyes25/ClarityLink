#!/usr/bin/env python3
"""Summarises the module's cluster111.log after a rendering evaluation.

Lines look like "<epoch_ms> <message>". For each decoder session it reports
the configured geometry, rendered-frame rate (from the 'rendered frame #N'
milestones the module logs at #1 and every 300 frames), frame-timing hitches
(gaps between rendered frames over 50 ms / 100 ms, from the module's timing
fields), and whether the factory page was restored after the stream ended.
"""
import re
import sys
from typing import Iterable, Optional

LINE = re.compile(r"^(\d{10,}) (.*)$")
FRAME = re.compile(r"Display 1 rendered frame #(\d+)")
TIMING = re.compile(r"maxGapMs=(\d+) gaps>50ms=(\d+) gaps>100ms=(\d+)")
SESSION_TIMING = re.compile(r"^decoder timing for session: frames=(\d+); fps=(\S+) " + TIMING.pattern)


def parse(lines: Iterable[str]) -> list:
    sessions, cur = [], None
    for raw in lines:
        m = LINE.match(raw.strip())
        if not m:
            continue
        ts, msg = int(m.group(1)), m.group(2)
        if msg.startswith("decoder started"):
            cur = {"config": msg[len("decoder started"):].strip(), "frames": [], "restored": False,
                   "ended": None, "windows": [], "total": None}
            sessions.append(cur)
        elif cur is not None:
            f = FRAME.search(msg)
            s = SESSION_TIMING.match(msg)
            if f:
                cur["frames"].append((ts, int(f.group(1))))
                t = TIMING.search(msg)
                if t:
                    cur["windows"].append(tuple(int(x) for x in t.groups()))
            elif s:
                cur["total"] = {"frames": int(s.group(1)), "fps": s.group(2), "max_gap_ms": int(s.group(3)),
                                "gaps_50": int(s.group(4)), "gaps_100": int(s.group(5))}
            elif msg.startswith("session ended"):
                cur["ended"] = msg
            elif msg.startswith("restored factory navigation page content"):
                cur["restored"] = True
    return sessions


def fps(frames: list) -> Optional[float]:
    if len(frames) < 2:
        return None
    (t0, n0), (t1, n1) = frames[0], frames[-1]
    return (n1 - n0) * 1000.0 / (t1 - t0) if t1 > t0 else None


def timing_text(session: dict) -> str:
    total = session["total"]
    if total:
        verdict = "smooth" if total["gaps_50"] == 0 else f"{total['gaps_50']} hitches"
        return (f"worst gap {total['max_gap_ms']} ms; gaps>50ms={total['gaps_50']}; "
                f"gaps>100ms={total['gaps_100']} ({verdict})")
    if session["windows"]:
        worst = max(w[0] for w in session["windows"])
        return (f"worst gap so far {worst} ms; gaps>50ms={sum(w[1] for w in session['windows'])} "
                f"(session total not logged)")
    return "no timing data (older module build?)"


def main(path: str) -> int:
    with open(path, errors="replace") as f:
        sessions = parse(f)
    if not sessions:
        print("no decoder sessions found (was the cluster on its navigation page?)")
        return 1
    for i, s in enumerate(sessions, 1):
        rate = fps(s["frames"])
        last = s["frames"][-1][1] if s["frames"] else 0
        print(f"session {i}: {s['config']}; frames>={last}; "
              f"rate={'%.1f fps' % rate if rate else 'n/a (<300 frames)'}; "
              f"ended={'yes' if s['ended'] else 'no'}; factory page restored={'yes' if s['restored'] else 'no'}")
        print(f"  timing: {timing_text(s)}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]) if len(sys.argv) == 2 else 2)
