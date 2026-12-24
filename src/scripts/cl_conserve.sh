#!/system/bin/sh
# On-unit resource saver (issue #234). Runs as root in the background, when
# /data/local/tmp/cl_conserve.list exists and the kill switch is off. After a settle delay it
# force-stops each package in the list (one per line, # for comments) and logs memory before
# and after. Nothing persistent is changed: a force-stopped app starts again when it is opened.
#   cl_conserve.sh [delay-seconds]         from jmcs_wrapper.sh; runs once per boot
#   cl_conserve.sh <delay-seconds> wake    from cl_usbwake.sh, each time the car comes on
# The wake run is needed because car-off only suspends the unit: the factory restarts its
# navigation app at every car-off, so stopping it at boot alone helped the first drive only
# (2026-12-23). An app in front is in use and is left alone; one the factory starts again
# right away is stopped once more, then left, so this never fights the factory in a loop.
# The CL_* overrides exist for tests/check_conserve.sh only.
D=${CL_DIR:-/data/local/tmp}
BB=${CL_BB:-/system/xbin/busybox}
AM=${CL_AM:-/system/bin/am}
PROC=${CL_PROC:-/proc}
LIST=$D/cl_conserve.list
LOG=$D/cl_conserve.log
MARK=$D/cl_conserve.boot
LOG_MAX_BYTES=16384
SETTLE_S=${CL_SETTLE_S:-2}
RESTART_CHECK_S=${CL_RESTART_CHECK_S:-20}
FOREGROUND_SCORE=0   # oom_score_adj Android gives the app on screen; background apps are higher

[ -f "$LIST" ] || exit 0
[ -e "$D/cp_disable" ] && exit 0
if [ "${2:-}" != wake ]; then
    boot="$(cat "$PROC/sys/kernel/random/boot_id" 2>/dev/null)"
    if [ -n "$boot" ]; then
        [ "$(cat "$MARK" 2>/dev/null)" = "$boot" ] && exit 0
        echo "$boot" > "$MARK"
    fi
fi
memfree() { $BB awk '/^MemFree:|^Cached:/ { s += $2 } END { print s }' "$PROC/meminfo"; }
log() {
    if [ "$($BB stat -c %s "$LOG" 2>/dev/null || echo 0)" -gt $LOG_MAX_BYTES ]; then
        $BB tail -n 100 "$LOG" > "$LOG.tmp" && mv -f "$LOG.tmp" "$LOG"
    fi
    echo "$($BB date +%s)000 conserve: $*" >> "$LOG"
}

stop_listed() {  # stop_listed <note for the log>
    for pkg in $($BB grep -v '^#' "$LIST"); do
        pid="$($BB pidof "$pkg")"
        [ -n "$pid" ] || continue
        if [ "$(cat "$PROC/${pid%% *}/oom_score_adj" 2>/dev/null)" = $FOREGROUND_SCORE ]; then
            log "$pkg is in use (pid $pid); left running"
            continue
        fi
        before="$(memfree)"
        "$AM" force-stop "$pkg" >/dev/null 2>&1
        sleep "$SETTLE_S"
        log "force-stopped $pkg (pid $pid)$1; free+cached kB $before -> $(memfree)"
    done
}

sleep "${1:-90}"
[ -e "$D/cp_disable" ] && exit 0
stop_listed ""
sleep "$RESTART_CHECK_S"
[ -f "$LIST" ] || exit 0
stop_listed " again, started by another component"
