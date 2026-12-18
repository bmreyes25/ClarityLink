#!/usr/bin/env python3
import os
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "eval"))
import analyze_log  # noqa: E402

LOG = """1700000000000 connected to @cp_s111
1700000000100 decoder started 584x192@0,20 fade=10/26
1700000000200 Display 1 rendered frame #1
1700000010200 Display 1 rendered frame #301
1700000020200 Display 1 rendered frame #601
1700000020300 session ended: EOFException: null
1700000020400 restored factory navigation page content
""".splitlines()


class AnalyzeLogTests(unittest.TestCase):
    def test_rate_and_restore(self):
        s = analyze_log.parse(LOG)
        self.assertEqual(len(s), 1)
        self.assertAlmostEqual(analyze_log.fps(s[0]["frames"]), 30.0)
        self.assertTrue(s[0]["restored"])
        self.assertIn("584x192", s[0]["config"])

    def test_no_restore_detected(self):
        s = analyze_log.parse(LOG[:-1])
        self.assertFalse(s[0]["restored"])

    def test_short_session_has_no_rate(self):
        s = analyze_log.parse(LOG[:3])
        self.assertIsNone(analyze_log.fps(s[0]["frames"]))

    def test_timing_fields_and_session_total(self):
        log = [
            "1700000000100 decoder started 584x192@0,20 fade=10/26",
            "1700000000200 Display 1 rendered frame #1",
            "1700000010200 Display 1 rendered frame #301; last 300: fps=30.0 maxGapMs=41 gaps>50ms=0 gaps>100ms=0",
            "1700000020200 Display 1 rendered frame #601; last 300: fps=29.9 maxGapMs=72 gaps>50ms=1 gaps>100ms=0",
            "1700000020250 decoder timing for session: frames=601; fps=30.0 maxGapMs=72 gaps>50ms=1 gaps>100ms=0",
        ]
        s = analyze_log.parse(log)[0]
        self.assertEqual(s["windows"], [(41, 0, 0), (72, 1, 0)])
        self.assertEqual(s["total"]["max_gap_ms"], 72)
        self.assertEqual(s["total"]["gaps_50"], 1)
        self.assertIn("1 hitches", analyze_log.timing_text(s))
        self.assertAlmostEqual(analyze_log.fps(s["frames"]), 30.0)

    def test_old_build_has_no_timing(self):
        s = analyze_log.parse(LOG)[0]
        self.assertEqual(analyze_log.timing_text(s), "no timing data (older module build?)")


if __name__ == "__main__":
    unittest.main()
