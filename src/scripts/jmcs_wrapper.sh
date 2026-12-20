#!/system/bin/sh
# Run by the boot launcher (/system/bin/jmcs). Runs the stock jmcs (copied to
# /data/local/tmp/jmcs.real) with the hook preloaded. If the hook library is
# missing, or /data/local/tmp/cp_disable exists, stock jmcs runs unhooked.
D=/data/local/tmp
BB=/system/xbin/busybox
REAL=$D/jmcs.real
HOOK=$D/libcp_p2.so
# Helpers run in their own session (setsid): init kills the whole jmcs process group when
# jmcs exits, which used to end them mid-sleep after a jmcs restart.
# Without the setsid applet they start as before, in the jmcs group.
if $BB setsid $BB true 2>/dev/null; then
    bg() { $BB setsid "$@" </dev/null >/dev/null 2>&1 & }
else
    bg() { ("$@" </dev/null >/dev/null 2>&1 &); }
fi
if [ -f "$HOOK" ] && [ ! -e $D/cp_disable ]; then
    export LD_PRELOAD="$HOOK"
    # Optional resource saver (src/scripts/conserve.sh): once per boot, in the background,
    # so jmcs starts without waiting. It does nothing unless cl_conserve.list exists.
    if [ -f $D/cl_conserve.list ] && [ -x $D/cl_conserve.sh ]; then
        bg $D/cl_conserve.sh 90
    fi
    # CarPlay recovery (cl_watchdog.sh): restarts this jmcs if the factory media service is
    # replaced under it. $$ is jmcs's pid, since the exec below keeps it.
    [ -x $D/cl_watchdog.sh ] && bg $D/cl_watchdog.sh $$
fi
# Boot and crash recorder (cl_bootlog.sh): keep the previous jmcs output, note each start
# (several starts in one boot show a restart race), and take one snapshot per boot.
mkdir -p $D/cl_boot
[ -f $D/jmcs_p2.log ] && mv -f $D/jmcs_p2.log $D/jmcs_p2.prev.log
if [ "$($BB stat -c %s $D/cl_boot/starts.log 2>/dev/null || echo 0)" -gt 32768 ]; then
    $BB tail -n 200 $D/cl_boot/starts.log > $D/cl_boot/starts.tmp && mv -f $D/cl_boot/starts.tmp $D/cl_boot/starts.log
fi
echo "$($BB date +%s) up $($BB cut -d' ' -f1 /proc/uptime) jmcs start pid $$ hook=${LD_PRELOAD:+on} v$(cat $D/claritylink.version 2>/dev/null)" >> $D/cl_boot/starts.log
[ -x $D/cl_bootlog.sh ] && bg $D/cl_bootlog.sh 150
exec "$REAL" >$D/jmcs_p2.log 2>&1
