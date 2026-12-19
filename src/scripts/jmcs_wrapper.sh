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
exec "$REAL" >/data/local/tmp/jmcs_p2.log 2>&1
