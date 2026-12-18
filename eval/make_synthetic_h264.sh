#!/bin/bash
# Generates the non-sensitive synthetic test clip: ffmpeg's testsrc2 pattern
# (moving colour pattern with a running counter), 584x192, 70 s (longer than a 60 s run, so it never loops), H.264
# Constrained Baseline, one slice per frame, 1 reference frame and an IDR every
# 300 frames (10 s), like a low-latency CarPlay stream, raw Annex-B. With the x264
# default of 3 references the Tegra decoder held ~3 frames and flushed them at
# every IDR (measured 2026-12-17: ~1 hitch per IDR).
# Raw Annex-B carries no frame timing; fixture_server paces it (default 30 fps).
# Output: eval/build/synthetic_584x192_30.h264
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
OUT=build/synthetic_584x192_30.h264
WIDTH=584; HEIGHT=192; FPS=30; SECONDS_LEN=70; GOP=300; REFS=1

ffmpeg -hide_banner -loglevel error -y \
    -f lavfi -i "testsrc2=size=${WIDTH}x${HEIGHT}:rate=${FPS}" -t "$SECONDS_LEN" \
    -c:v libx264 -profile:v baseline -level 3.0 -pix_fmt yuv420p \
    -x264-params "keyint=${GOP}:min-keyint=${GOP}:scenecut=0:bframes=0:ref=${REFS}:slices=1" \
    -f h264 "$OUT"

ffprobe -v error -count_frames -show_entries stream=profile,width,height,nb_read_frames \
    -of default=nw=1 "$OUT"
shasum -a 256 "$OUT"
