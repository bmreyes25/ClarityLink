#!/usr/bin/env python3
"""Generate bounded synthetic navigation-sized H.264 streams for API 17 labs."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess


PROFILES = {
    "primary": (800, 480),
    "clarity-secondary": (640, 400),
    "civic-reference": (584, 192),
}
FPS = 30
SECONDS = 3


def generate(output_dir: Path, ffmpeg: str = "ffmpeg") -> dict[str, object]:
    executable = shutil.which(ffmpeg)
    if executable is None:
        raise RuntimeError("FFmpeg with libx264 is required to generate qualification media")
    output_dir.mkdir(parents=True, exist_ok=True)
    generated: dict[str, dict[str, object]] = {}
    for name, (width, height) in PROFILES.items():
        output = output_dir / (name + ".h264")
        command = [
            executable, "-hide_banner", "-loglevel", "error", "-y",
            "-f", "lavfi", "-i", f"testsrc2=size={width}x{height}:rate={FPS}",
            "-frames:v", str(FPS * SECONDS), "-an", "-r", str(FPS), "-c:v", "libx264",
            "-preset", "ultrafast", "-tune", "zerolatency", "-profile:v", "baseline",
            "-level:v", "3.1", "-pix_fmt", "yuv420p", "-crf", "26",
            "-x264-params", f"bframes=0:repeat-headers=1:scenecut=0:keyint={FPS}:min-keyint={FPS}",
            "-f", "h264", str(output),
        ]
        result = subprocess.run(command, capture_output=True, text=True, timeout=60, check=False)
        if result.returncode != 0 or not output.is_file() or output.stat().st_size == 0:
            raise RuntimeError("FFmpeg failed for " + name + ": " + result.stderr.strip()[-600:])
        data = output.read_bytes()
        if len(data) > 8 * 1024 * 1024 or not (data.startswith(b"\x00\x00\x00\x01") or
                data.startswith(b"\x00\x00\x01")):
            raise RuntimeError("generated H.264 stream is empty, oversized, or not Annex-B: " + name)
        generated[name] = {
            "file": output.name,
            "width": width,
            "height": height,
            "fps": FPS,
            "frames": FPS * SECONDS,
            "bytes": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        }
    ffmpeg_version = subprocess.run([executable, "-version"], capture_output=True,
                                    text=True, timeout=10, check=True).stdout.splitlines()[0]
    manifest = {
        "evidence": "synthetic_testsrc2_not_vehicle_media",
        "ffmpeg": ffmpeg_version,
        "encoder": "libx264 baseline, zerolatency, no B frames, one-second GOP",
        "profiles": generated,
    }
    (output_dir / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--ffmpeg", default="ffmpeg")
    args = parser.parse_args()
    try:
        print(json.dumps(generate(args.output_dir, args.ffmpeg), sort_keys=True))
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        parser.error(str(error))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
