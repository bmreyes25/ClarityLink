#!/bin/bash
# Builds the rendering fixture and synthetic clip, then checks the fixture's
# own parser against ffprobe and the log analyzer against a synthetic log.
set -euo pipefail
cd "$(dirname "$0")/.."
bash eval/build.sh >/dev/null
bash eval/make_synthetic_h264.sh >/dev/null
CLIP=eval/build/synthetic_584x192_30.h264
probe="$(ffprobe -v error -count_frames -show_entries stream=profile,width,height,nb_read_frames -of csv=p=0 "$CLIP")"
[[ "$probe" == "Constrained Baseline,584,192,2100" ]] || { echo "FAIL: clip probe $probe"; exit 1; }
parsed="$(eval/build/fixture_parse_host "$CLIP")"
[[ "$parsed" == *"frames=2100 idr=7 first_type=5 config_first_type=7"* ]] || { echo "FAIL: parser $parsed"; exit 1; }
source src/scripts/toolchain.sh
LLVM="$LLVM_BIN"
hdr="$("$LLVM/llvm-readelf" -h -S eval/build/fixture_server)"
grep -q 'Machine:.*ARM' <<<"$hdr" || { echo "FAIL: fixture not ARM"; exit 1; }
grep -q '\.gnu\.hash' <<<"$hdr" && { echo "FAIL: gnu hash"; exit 1; }
imports_out="$(bash tests/check_native_imports.sh eval/build/fixture_server)" || { echo "FAIL: fixture imports not in Clarity API 17 libc"; exit 1; }
[[ "$imports_out" == SKIP* ]] && echo "  (fixture import check skipped: no CLARITYLINK_SYSTEM_TAR)"
python3 -I -W ignore tests/test_analyze_log.py 2>&1 | tail -1 | grep -q '^OK' || { echo "FAIL: analyze_log tests"; exit 1; }
python3 -I -W ignore tests/test_analyze_capture.py 2>&1 | tail -1 | grep -q '^OK' || { echo "FAIL: analyze_capture tests"; exit 1; }
echo "PASS: clip 584x192 Constrained Baseline 2100 frames; parser agrees (7 IDR, 1 ref, starts on IDR, SPS config); ARM fixture; analyzer tests OK"
