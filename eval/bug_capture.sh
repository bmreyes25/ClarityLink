#!/bin/bash
# Low-overhead, size-capped capture on the head unit for issue #234 (needs root via su).
#   HU_ADDR=<ip>:5555 eval/bug_capture.sh start    # before the drive
#   HU_ADDR=<ip>:5555 eval/bug_capture.sh stop     # after the drive: stops, pulls, cleans up
#   HU_ADDR=<ip>:5555 eval/bug_capture.sh status
# On the unit: one shell loop plus two logcat processes (about 2-3 MB RAM), files capped at
# about 16 MB in /data/local/tmp/cl_capture. Every 5 s: memory, load, total CPU and the
# CPU counters of every process (procstat.txt, from /proc/<pid>/stat; `top` was dropped
# because it cost 5-8% CPU and misreported). Every 15 s: per-thread counters of jmcs,
# externaldisplay, mediaserver, surfaceflinger and the factory phonecoordination service, nvmap total and temperatures. Every 60 s:
# a dmesg snapshot (30 rotating files). eval/analyze_capture.py summarises the result.
# Nothing is changed outside /data/local/tmp. Pulled files go to
# $CLARITYLINK_PRIVATE_DIR/bug-logs/capture-<time>/ (they can contain device identifiers).
set -euo pipefail
cd "$(dirname "$0")/../src"
# shellcheck source=SCRIPTDIR/../src/scripts/common.sh
source scripts/common.sh
clarity_connect

DIR=/data/local/tmp/cl_capture
SCRIPT=/data/local/tmp/cl_capture.sh

device_script() {
    cat <<'SH'
#!/system/bin/sh
D=/data/local/tmp/cl_capture
BB=/system/xbin/busybox
mkdir -p $D
logcat -v time -b main -b system -f $D/logcat.txt -r 1024 -n 6 '*:W' ActivityManager:I WindowManager:I &
echo $! > $D/pids
logcat -v time -b events -f $D/events.txt -r 512 -n 2 &
echo $! >> $D/pids
echo $$ >> $D/pids
cap() { [ "$($BB stat -c %s "$1" 2>/dev/null || echo 0)" -gt 2097152 ] && $BB mv "$1" "$1.1"; }
n=0
while [ -f $D/run ]; do
    {
        echo "== $($BB date +%s) up $($BB cut -d' ' -f1 /proc/uptime) load $(cat /proc/loadavg)"
        $BB grep -E '^(MemFree|LowFree|Cached|SwapFree|Dirty|Writeback):' /proc/meminfo | $BB tr -s ' ' | $BB tr '\n' ' '
        echo
        $BB head -1 /proc/stat
        $BB grep -E '^(pgmajfault|pswpin|pswpout|allocstall)' /proc/vmstat | $BB tr '\n' ' '
        echo
    } >> $D/stats.txt
    {
        echo "== $($BB date +%s)"
        $BB awk '{ i = index($0, ") "); split(substr($0, i + 2), a, " "); print $1, substr($0, index($0, "("), i - index($0, "(") + 1), a[12], a[13] }' /proc/[0-9]*/stat 2>/dev/null
    } >> $D/procstat.txt
    if [ $((n % 3)) -eq 0 ]; then
        {
            echo "== $($BB date +%s)"
            for p in $($BB pidof jmcs.real) $($BB pidof com.mitsubishielectric.ada.app.externaldisplay) $($BB pidof mediaserver) $($BB pidof surfaceflinger) $($BB pidof com.mitsubishielectric.ada.appservice.phonecoordination); do
                $BB awk -v p="$p" '{ i = index($0, ") "); split(substr($0, i + 2), a, " "); print p, $1, substr($0, index($0, "("), i - index($0, "(") + 1), a[12], a[13] }' /proc/"$p"/task/[0-9]*/stat 2>/dev/null
            done
            [ -f /d/nvmap/iovmm/clients ] && $BB tail -n 1 /d/nvmap/iovmm/clients
            for z in /sys/class/thermal/thermal_zone*; do echo "$z $(cat $z/temp 2>/dev/null)"; done
            cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq 2>/dev/null | $BB tr '\n' ' '
            echo
        } >> $D/threads.txt
    fi
    if [ $((n % 12)) -eq 0 ]; then
        dmesg > $D/dmesg.$(( (n / 12) % 30 )).txt 2>/dev/null
    fi
    cap $D/stats.txt
    cap $D/threads.txt
    cap $D/procstat.txt
    n=$((n + 1))
    sleep 5
done
SH
}

case "${1:-}" in
    start)
        tmp="$(mktemp)"; trap 'rm -f "$tmp"' EXIT
        device_script > "$tmp"
        "$ADB" -s "$HU" push "$tmp" "$SCRIPT" >/dev/null
        hu_su "mkdir -p $DIR && touch $DIR/run && chmod 755 $SCRIPT"
        # su kills its own children when it exits (nohup/setsid did not survive on this unit);
        # start-stop-daemon -b fully detaches the script.
        hu_su "$BB start-stop-daemon -S -b -x $SCRIPT" || true
        # Right after boot the unit can take several seconds to start logcat and write the pids.
        for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
            sleep 1
            if hu_su "cat $DIR/pids 2>/dev/null | $BB wc -l" | grep -q 3; then
                echo "capture running in $DIR"; exit 0
            fi
        done
        echo "capture did not confirm within 15 s; check with: HU_ADDR=$HU $0 status" >&2
        exit 1
        ;;
    status)
        hu_su "ls -l $DIR; $BB du -sh $DIR; for p in \$(cat $DIR/pids 2>/dev/null); do [ -d /proc/\$p ] && echo running \$p; done"
        ;;
    stop)
        hu_su "rm -f $DIR/run; for p in \$(cat $DIR/pids 2>/dev/null); do kill \$p 2>/dev/null; done; sleep 1"
        OUT="$CLARITYLINK_PRIVATE_DIR/bug-logs/capture-$(date +%Y%m%d-%H%M%S)"
        mkdir -p "$OUT"; chmod 700 "$CLARITYLINK_PRIVATE_DIR/bug-logs" "$OUT"
        hu_su "cp /data/local/tmp/cp_p2.log $DIR/ 2>/dev/null; cp /data/data/com.mitsubishielectric.ada.app.externaldisplay/files/cluster111.log $DIR/ 2>/dev/null; dmesg > $DIR/dmesg.final.txt; chmod -R 755 $DIR"
        "$ADB" -s "$HU" pull "$DIR/." "$OUT/" >/dev/null
        hu_su "rm -rf $DIR $SCRIPT"
        echo "Pulled to $OUT and removed the capture from the unit:"
        ls -la "$OUT"
        ;;
    *)
        echo "usage: HU_ADDR=<ip>:5555 $0 start|status|stop" >&2; exit 2 ;;
esac
