#!/system/bin/sh
# Bind-mounted over /system/bin/jmcs. Runs the stock jmcs (copied to
# /data/local/tmp/jmcs.real) with the hook preloaded. If the hook library is
# missing, or /data/local/tmp/cp_disable exists, stock jmcs runs unhooked.
REAL=/data/local/tmp/jmcs.real
HOOK=/data/local/tmp/libcp_p2.so
if [ -f "$HOOK" ] && [ ! -e /data/local/tmp/cp_disable ]; then
    export LD_PRELOAD="$HOOK"
    # Optional resource saver (src/scripts/conserve.sh): once per boot, in the background,
    # so jmcs starts without waiting. It does nothing unless cl_conserve.list exists.
    if [ -f /data/local/tmp/cl_conserve.list ] && [ -x /data/local/tmp/cl_conserve.sh ]; then
        (/data/local/tmp/cl_conserve.sh 90 </dev/null >/dev/null 2>&1 &)
    fi
fi
# Boot and crash recorder (cl_bootlog.sh): keep the previous jmcs output, note each start
# (several starts in one boot show a restart race), and take one snapshot per boot.
D=/data/local/tmp
BB=/system/xbin/busybox
mkdir -p $D/cl_boot
[ -f $D/jmcs_p2.log ] && mv -f $D/jmcs_p2.log $D/jmcs_p2.prev.log
if [ "$($BB stat -c %s $D/cl_boot/starts.log 2>/dev/null || echo 0)" -gt 32768 ]; then
    $BB tail -n 200 $D/cl_boot/starts.log > $D/cl_boot/starts.tmp && mv -f $D/cl_boot/starts.tmp $D/cl_boot/starts.log
fi
echo "$($BB date +%s) up $($BB cut -d' ' -f1 /proc/uptime) jmcs start pid $$ hook=${LD_PRELOAD:+on}" >> $D/cl_boot/starts.log
if [ -x $D/cl_bootlog.sh ]; then
    ($D/cl_bootlog.sh 150 </dev/null >/dev/null 2>&1 &)
fi
exec "$REAL" >$D/jmcs_p2.log 2>&1
