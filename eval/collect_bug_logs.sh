#!/bin/bash
# Read-only snapshot of head-unit state for a bug report. Changes nothing on the unit.
#   HU_ADDR=<ip>:5555 eval/collect_bug_logs.sh
# Output goes to $CLARITYLINK_PRIVATE_DIR/bug-logs/<time>/ (outside the repository):
# Android logs can contain device identifiers, so review before sharing anything.
# Run it right after the problem happens and before any reboot: logcat and dmesg
# are ring buffers that a reboot clears.
set -euo pipefail
cd "$(dirname "$0")/../src"
# shellcheck source=SCRIPTDIR/../src/scripts/common.sh
source scripts/common.sh
clarity_connect

OUT="$CLARITYLINK_PRIVATE_DIR/bug-logs/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$OUT"
chmod 700 "$CLARITYLINK_PRIVATE_DIR/bug-logs" "$OUT"
PKG=com.mitsubishielectric.ada.app.externaldisplay

grab() {  # grab <file> <root command>
    hu_su "$2" > "$OUT/$1" 2>&1 || echo "(command failed)" >> "$OUT/$1"
    printf "  %-22s %8s bytes\n" "$1" "$(wc -c < "$OUT/$1" | tr -d ' ')"
}

echo "Collecting into $OUT"
grab uptime.txt          "cat /proc/uptime; date"
grab version.txt         "cat /data/local/tmp/claritylink.version"
grab logcat.txt          "logcat -d -v time -b main -b system"
grab logcat-events.txt   "logcat -d -v time -b events"
grab dmesg.txt           "dmesg"
grab cp_p2.log           "cat /data/local/tmp/cp_p2.log"
grab jmcs_p2.log         "cat /data/local/tmp/jmcs_p2.log"
grab cluster111.log      "cat /data/data/$PKG/files/cluster111.log"
grab meminfo.txt         "cat /proc/meminfo"
grab ps.txt              "ps -t -p -P"
grab top.txt             "top -n 1 -t -m 40"
grab mounts.txt          "mount"
grab dumpsys-meminfo.txt "dumpsys meminfo"
grab dumpsys-display.txt "dumpsys display"
grab dumpsys-sf.txt      "dumpsys SurfaceFlinger"
grab media-player.txt    "dumpsys media.player"
grab nvmap.txt           "for f in /d/nvmap/*/clients /sys/kernel/debug/nvmap/*/clients; do [ -f \$f ] && { echo == \$f; cat \$f; }; done"
grab thermal.txt         "for z in /sys/class/thermal/thermal_zone*; do echo \$z \$(cat \$z/type 2>/dev/null) \$(cat \$z/temp 2>/dev/null); done"
grab cpufreq.txt         "cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq /sys/devices/system/cpu/online 2>/dev/null"
grab jmcs_p2.prev.log    "cat /data/local/tmp/jmcs_p2.prev.log"
grab last_kmsg.txt       "cat /proc/last_kmsg"
grab boot-script-log.txt "cat /data/local/tmp/log"
grab conserve.log        "cat /data/local/tmp/cl_conserve.log"
grab watchdog.log        "cat /data/local/tmp/cl_boot/watchdog.log"
grab usbwake.log         "cat /data/local/tmp/cl_boot/usbwake.log"
grab mcs-guard.log       "cat /data/data/com.mitsubishielectric.ada.framework.mcservice/files/claritylink_guard.log"
grab carplay-guard.log   "cat /data/data/com.mitsubishielectric.ada.appservice.carplayapservice/files/claritylink_guard.log"
grab navi-guard.log      "cat /data/data/com.mitsubishielectric.ada.appservice.navigation/files/claritylink_guard.log"
grab jmcs-starts.log     "cat /data/local/tmp/cl_boot/starts.log"
grab boot-snapshots.txt  "for f in /data/local/tmp/cl_boot/boot-*.txt; do [ -f \$f ] && { echo \"##### \$f\"; cat \$f; }; done"
grab crash-files.txt     "ls -l /data/system/dropbox /data/tombstones /data/anr"
echo "Done. Nothing on the unit was changed."
