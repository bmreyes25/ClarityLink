"""Checks the deterministic, synthetic H.264 workload generator."""

import importlib.util
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools/generate_civic_qualification_media.py"
SPEC = importlib.util.spec_from_file_location("civic_qualification_media", SCRIPT)
MEDIA = importlib.util.module_from_spec(SPEC)
assert SPEC.loader is not None
SPEC.loader.exec_module(MEDIA)


class CivicQualificationMediaTests(unittest.TestCase):
    def test_generates_bounded_api17_annex_b_workloads(self):
        if shutil.which("ffmpeg") is None or shutil.which("ffprobe") is None:
            self.fail("FFmpeg and ffprobe are required by the documented test environment")
        with tempfile.TemporaryDirectory(prefix="cl-civic-media-") as temp:
            output = Path(temp)
            manifest = MEDIA.generate(output)
            self.assertEqual(manifest["evidence"], "synthetic_testsrc2_not_vehicle_media")
            self.assertEqual(set(manifest["profiles"]), set(MEDIA.PROFILES))
            for name, (width, height) in MEDIA.PROFILES.items():
                profile = manifest["profiles"][name]
                stream = output / profile["file"]
                self.assertEqual((profile["width"], profile["height"]), (width, height))
                self.assertEqual(profile["fps"], 30)
                self.assertEqual(profile["frames"], 90)
                self.assertGreater(profile["bytes"], 0)
                self.assertLessEqual(profile["bytes"], 8 * 1024 * 1024)
                self.assertTrue(stream.read_bytes().startswith(b"\x00\x00\x00\x01"))
                probe = subprocess.run(
                    ["ffprobe", "-v", "error", "-framerate", "30", "-f", "h264", "-count_frames", "-select_streams", "v:0",
                     "-show_entries", "stream=width,height,nb_read_frames,avg_frame_rate,profile",
                     "-of", "default=noprint_wrappers=1", str(stream)],
                    capture_output=True, text=True, timeout=20, check=True,
                ).stdout
                fields = dict(line.split("=", 1) for line in probe.splitlines() if "=" in line)
                self.assertEqual((int(fields["width"]), int(fields["height"])), (width, height))
                self.assertEqual(int(fields["nb_read_frames"]), 90)
                self.assertEqual(fields["avg_frame_rate"], "30/1")
                self.assertEqual(fields["profile"], "Constrained Baseline")


if __name__ == "__main__":
    unittest.main()
