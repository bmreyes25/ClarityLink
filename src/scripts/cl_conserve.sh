#!/system/bin/sh
# On-unit resource saver (issue #234). Runs as root, once per boot, started in the
# background by jmcs_wrapper.sh when /data/local/tmp/cl_conserve.list exists and the
# kill switch is off. After a settle delay it force-stops each package in the list
# (one per line, # for comments), then logs memory before and after and whether the
# package was started again by something else. Nothing persistent is changed: a
# force-stopped app starts again when it is opened or on the next boot without the list.
#   cl_conserve.sh [delay-seconds]
D=/data/local/tmp
LIST=$D/cl_conserve.list
LOG=$D/cl_conserve.log
MARK=$D/cl_conserve.boot
BB=/system/xbin/busybox
RESTART_CHECK_S=20

[ -f "$LIST" ] || exit 0
[ -e "$D/cp_disable" ] && exit 0
boot="$(cat /proc/sys/kernel/random/boot_id 2>/dev/null)"
if [ -n "$boot" ]; then
    [ "$(cat "$MARK" 2>/dev/null)" = "$boot" ] && exit 0
    echo "$boot" > "$MARK"
fi
memfree() { $BB awk '/^MemFree:|^Cached:/ { s += $2 } END { print s }' /proc/meminfo; }
log() { echo "$($BB date +%s)000 conserve: $*" >> "$LOG"; }

sleep "${1:-90}"
[ -e "$D/cp_disable" ] && exit 0
for pkg in $($BB grep -v '^#' "$LIST"); do
    pid="$($BB pidof "$pkg")"
    before="$(memfree)"
    /system/bin/am force-stop "$pkg" >/dev/null 2>&1
    sleep 2
    log "force-stopped $pkg (pid ${pid:-none}); free+cached kB $before -> $(memfree)"
done
sleep "$RESTART_CHECK_S"
for pkg in $($BB grep -v '^#' "$LIST"); do
    pid="$($BB pidof "$pkg")"
    [ -n "$pid" ] && log "$pkg running again after ${RESTART_CHECK_S}s (pid $pid): started by another component"
done
