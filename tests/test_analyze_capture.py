#!/usr/bin/env python3
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "eval"))
import analyze_capture  # noqa: E402

PROCSTAT = """== 1700000000
1 (init) 10 10
200 (jmcs.real) 1000 500
300 (Binder thread #1) 5 5
== 1700000005
1 (init) 10 10
200 (jmcs.real) 1250 500
300 (Binder thread #1) 55 5
== 1700000010
200 (jmcs.real) 1350 600
400 (surfaceflinger) 0 0
"""
THREADS = """== 1700000000
200 201 (DecoderOut) 100 0
200 202 (AirPlayScreenRe) 50 0
== 1700000010
200 201 (DecoderOut) 400 0
200 202 (AirPlayScreenRe) 60 0
"""
CLUSTER = "1700000003000 camera shown: RearWideCameraDisplayActivity; map streaming=true\n"


class AnalyzeCaptureTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        for name, text in (("procstat.txt", PROCSTAT), ("threads.txt", THREADS), ("cluster111.log", CLUSTER)):
            with open(os.path.join(self.dir, name), "w") as f:
                f.write(text)

    def test_per_interval_cpu_in_percent_of_one_core(self):
        intervals = analyze_capture.deltas(analyze_capture.process_samples(self.dir))
        self.assertEqual(len(intervals), 2)
        _, secs, usage = intervals[0]
        self.assertEqual(secs, 5)
        self.assertAlmostEqual(usage["(jmcs.real)"], 50.0)
        self.assertAlmostEqual(usage["(Binder thread #1)"], 10.0)
        self.assertAlmostEqual(usage["(init)"], 0.0)

    def test_processes_that_appear_or_vanish_are_ignored_for_that_interval(self):
        _, _, usage = analyze_capture.deltas(analyze_capture.process_samples(self.dir))[1]
        self.assertAlmostEqual(usage["(jmcs.real)"], 40.0)
        self.assertNotIn("(surfaceflinger)", usage)
        self.assertNotIn("(init)", usage)

    def test_report_lists_events_and_busiest_threads(self):
        text = analyze_capture.report(self.dir, 5)
        self.assertIn("camera shown: RearWideCameraDisplayActivity", text)
        self.assertLess(text.index("camera shown"), text.index("60 %"))
        self.assertIn("30.0 %  200 (DecoderOut)", text)

    def test_empty_capture_is_reported_not_raised(self):
        self.assertIn("no procstat samples", analyze_capture.report(tempfile.mkdtemp(), 5))


if __name__ == "__main__":
    unittest.main()
