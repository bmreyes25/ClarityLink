#!/system/bin/sh
# On-unit diagnostic snapshot for the rendering test (run as root via su).
# Prints: the @cp_s111 listener in /proc/net/unix, whether the module's poller
# thread is alive in externaldisplay, and that process's open-fd count.
BB=/system/xbin/busybox
PKG=com.mitsubishielectric.ada.app.externaldisplay

echo "== @cp_s111 sockets (/proc/net/unix)"
$BB grep cp_s111 /proc/net/unix || echo "none"

PID=$($BB pidof $PKG)
echo "== externaldisplay pid: ${PID:-not running}"
if [ -n "$PID" ]; then
    echo "== all threads (module threads: Cluster111Polle, Cluster111Drain)"
    for t in /proc/$PID/task/*; do
        $BB cat $t/comm 2>/dev/null
    done | $BB sort | $BB uniq -c
    echo "== open fds: $($BB ls /proc/$PID/fd 2>/dev/null | $BB wc -l)"
fi

echo "== module log tail"
$BB tail -n 6 /data/data/$PKG/files/cluster111.log 2>/dev/null || echo "no module log"
