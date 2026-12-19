#!/bin/bash
# Isolated rendering evaluation on the head unit (parked).
#   HU_ADDR=<ip>:5555 ./eval/run_render_eval.sh [seconds=60] [fps=30]
#
# Requires only the Xposed module (INSTALL-CLARITY.md Stage 1). Does NOT touch
# jmcs, CarPlay, keys or the native hook: it refuses to run if the jmcs bind
# mount is present, and fixture_server refuses if @cp_s111 is already bound.
# Plug the iPhone in with factory CarPlay running to measure two concurrent
# decoders (Type110 on Display 0 + this fixture on Display 1).
set -euo pipefail
cd "$(dirname "$0")"
source ../src/scripts/common.sh
SECONDS_RUN="${1:-60}"
FPS="${2:-30}"
# CLIP may point at another Annex-B clip, e.g. build/grid_800x480.h264 from make_grid_h264.sh.
CLIP="${CLIP:-build/synthetic_584x192_30.h264}"
DEV_DIR=/data/local/tmp/cl_eval
LOG=/data/data/com.mitsubishielectric.ada.app.externaldisplay/files/cluster111.log

[[ -x build/fixture_server ]] || bash build.sh
[[ -f "$CLIP" ]] || bash make_synthetic_h264.sh
[[ -f "$CLIP" ]] || { echo "Error: clip $CLIP not found" >&2; exit 1; }
clarity_preflight

if [[ -n "$(hu "mount | grep jmcs")" ]]; then
    echo "Error: jmcs bind mount present (hook active). Run restore_stock.sh or reboot first." >&2
    exit 1
fi
if [[ -z "$(hu "pm path cn.autohack.coolui")" ]]; then
    echo "Error: module not installed (INSTALL-CLARITY.md Stage 1)." >&2
    exit 1
fi

# The module only runs if Honda Hack loaded it when Android last booted. Installing
# or updating it needs a real reboot, and switching the car off briefly may only put
# the head unit in standby. Compare the module's last 'attached' line with boot time.
boot_s="$(hu_su "echo \$(( \$($BB date +%s) - \$($BB cut -d. -f1 /proc/uptime) ))" | tr -dc '0-9')"
attach_ms="$(hu_su "$BB grep externaldisplay.attached $LOG 2>/dev/null | $BB tail -n 1" | awk '{print $1}' | tr -dc '0-9')"
if [[ -z "$boot_s" ]]; then
    echo "Error: could not read the head unit's boot time." >&2
    exit 1
fi
if [[ -z "$attach_ms" ]] || (( attach_ms / 1000 < boot_s )); then
    echo "Error: the module has not loaded since the head unit last booted" >&2
    echo "  (uptime $(hu "cat /proc/uptime" | awk '{print int($1)}') s; last 'externaldisplay attached' is older than that)." >&2
    echo "  Do a real reboot: car off, lock it, wait ~10 minutes, start it, then put the" >&2
    echo "  cluster on its navigation page. Do not use 'adb reboot'." >&2
    exit 1
fi
echo "Module loaded this boot (attached $(( attach_ms / 1000 - boot_s )) s after boot)."

out="results/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$out"
# adb push runs as the shell user, so stage in /data/local/tmp (shell-writable),
# then move into the root-only $DEV_DIR with su.
STAGE_BIN=/data/local/tmp/cl_eval_fixture_server.tmp
STAGE_CLIP=/data/local/tmp/cl_eval_clip.h264.tmp
"$ADB" -s "$HU" push build/fixture_server "$STAGE_BIN" >/dev/null
"$ADB" -s "$HU" push "$CLIP" "$STAGE_CLIP" >/dev/null
STAGE_DIAG=/data/local/tmp/cl_eval_diag.sh.tmp
"$ADB" -s "$HU" push diag.sh "$STAGE_DIAG" >/dev/null
hu_su "rm -rf $DEV_DIR && mkdir -p $DEV_DIR && chmod 700 $DEV_DIR && mv $STAGE_BIN $DEV_DIR/fixture_server && mv $STAGE_CLIP $DEV_DIR/clip.h264 && mv $STAGE_DIAG $DEV_DIR/diag.sh && chmod 700 $DEV_DIR/fixture_server"
staged="$(hu_su "[ -x $DEV_DIR/fixture_server ] && echo ok")"
if [[ "$staged" != *ok* ]]; then
    echo "Error: could not stage the fixture on the head unit." >&2
    hu_su "rm -f $STAGE_BIN $STAGE_CLIP; rm -rf $DEV_DIR"
    exit 1
fi
# Toolbox on Android 4.2 has no wc/tail; use busybox ($BB from common.sh).
start="$(hu_su "[ -f $LOG ] && $BB wc -l < $LOG || echo 0" | tr -dc '0-9')"
start="${start:-0}"

# The module only polls for a stream after the cluster has shown its nav page
# since this boot, so confirm that before streaming.
echo "--- latest module log lines:"
hu_su "[ -f $LOG ] && $BB tail -n 4 $LOG || echo no module log yet"
echo
echo "Switch the instrument cluster to its NAVIGATION page now."
echo "The last line above (or a new one in a few seconds) should be 'no stream source on @cp_s111 yet; waiting'."
if [[ -t 0 ]]; then
    read -r -p "Press Enter when the cluster shows the navigation page... " _
fi
echo "Streaming ${SECONDS_RUN}s at ${FPS} fps..."
hu_su "$DEV_DIR/fixture_server $DEV_DIR/clip.h264 $FPS $SECONDS_RUN" > "$out/fixture.txt" &
fixture_pid=$!
sleep 5
echo "--- on-unit diagnostics 5 s into the stream (saved to $out/diag.txt)"
hu_su "sh $DEV_DIR/diag.sh" | tee "$out/diag.txt"
wait "$fixture_pid" || true
echo "--- fixture output"
cat "$out/fixture.txt"
sleep 2  # let the module log the restore

hu_su "$BB tail -n +$((start + 1)) $LOG" > "$out/cluster111.log"
hu_su "rm -rf $DEV_DIR"
echo "--- module log summary ($out/cluster111.log)"
python3 -I analyze_log.py "$out/cluster111.log"
echo "Now confirm by eye: map area showed the moving test pattern; factory nav page returned at the end."
