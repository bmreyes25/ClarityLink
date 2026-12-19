#!/system/bin/sh
# Lightweight boot and crash recorder (issue #234 follow-up: startup "no device connected").
# Started in the background by jmcs_wrapper.sh; runs once per boot, sleeps, then writes one
# small filtered snapshot and exits. No loop, no resident process after the snapshot.
#   cl_bootlog.sh [delay-seconds]      (default 150)
# Output: /data/local/tmp/cl_boot/boot-<epoch>.txt, the newest KEEP boots kept. Pull it with
# eval/collect_bug_logs.sh. Holds log lines only (no packet contents or keys).
D=/data/local/tmp/cl_boot
BB=/system/xbin/busybox
KEEP=6
MARK=$D/last.boot

mkdir -p "$D"
boot="$(cat /proc/sys/kernel/random/boot_id 2>/dev/null)"
[ -n "$boot" ] && [ "$(cat "$MARK" 2>/dev/null)" = "$boot" ] && exit 0

sleep "${1:-150}"
OUT="$D/boot-$($BB date +%s).txt"
{
    echo "== boot $boot up $($BB cut -d' ' -f1 /proc/uptime) at $($BB date)"
    echo "== hook: kill switch $([ -e /data/local/tmp/cp_disable ] && echo ON || echo off); jmcs bind mounts $(mount | $BB grep -c jmcs); launcher $([ -f /system/bin/jmcs.stock ] && echo yes || echo no); one-boot stock $([ -e /dev/.cl_stock ] && echo ON || echo off)"
    echo "== jmcs processes"; ps | $BB grep -E "jmcs|carplay"
    echo "== jmcs starts this boot (wrapper)"; $BB tail -n 8 "$D/starts.log" 2>/dev/null
    echo "== Honda Hack boot script log"; cat /data/local/tmp/log 2>/dev/null
    echo "== resource saver"; $BB tail -n 3 /data/local/tmp/cl_conserve.log 2>/dev/null
    echo "== hook log (tail)"; $BB tail -n 40 /data/local/tmp/cp_p2.log 2>/dev/null
    echo "== jmcs stdout this start (tail)"; $BB tail -n 30 /data/local/tmp/jmcs_p2.log 2>/dev/null
    echo "== jmcs stdout previous start (tail)"; $BB tail -n 30 /data/local/tmp/jmcs_p2.prev.log 2>/dev/null
    echo "== crashes recorded by Android since the last snapshot"
    $BB find /data/system/dropbox /data/tombstones /data/anr -type f -newer "$MARK" 2>/dev/null | $BB head -n 20
    echo "== kernel: usb, iAP, carplay"
    dmesg | $BB grep -i -E "usb 3-|iap|carplay|jchrdev|disconnect|reset" | $BB tail -n 60
    echo "== logcat: carplay, usb, jmcs, crashes (since boot)"
    logcat -d -v time -b main -b system -b events 2>/dev/null \
        | $BB grep -E "CarPlay|carplay|IAP|iAP|Iap|Wiap|Usb|USB|jmcs|Jmcs|AvApService.*(Device|Usb|connect)|FATAL|ANR in|has died|am_crash|am_anr|am_proc_died|Force finishing|pause timeout" \
        | $BB tail -n 400
} > "$OUT" 2>&1
# Log lines can name the phone: root-only. Marked done only now, so a jmcs restart that
# kills this run during the sleep leaves the next start to take the snapshot.
chmod 600 "$OUT"
[ -n "$boot" ] && echo "$boot" > "$MARK"
# Keep only the newest KEEP snapshots.
$BB ls -1t "$D"/boot-*.txt 2>/dev/null | $BB tail -n +$((KEEP + 1)) | while read -r old; do rm -f "$old"; done
