#!/bin/bash
# Bind-mounts the wrapper over /system/bin/jmcs and restarts jmcs. In-memory
# only: a reboot returns to stock unless install_boot_persistence.sh was run.
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_preflight
SU="$(su_master)"
echo "Root shell: $SU"

out="$(hu "$SU '
[ -x /data/local/tmp/jmcs.real ] || { echo missing jmcs.real; exit 1; }
[ -x /data/local/tmp/jmcs_p2_wrapper.sh ] || { echo missing wrapper; exit 1; }
setprop ctl.stop jmcs
sleep 2
$BB umount /system/bin/jmcs 2>/dev/null
$BB mount --bind /data/local/tmp/jmcs_p2_wrapper.sh /system/bin/jmcs
setprop ctl.start jmcs
sleep 3
echo svc=\$(getprop init.svc.jmcs)
echo init_mounts=\$($BB grep -c /system/bin/jmcs /proc/1/mounts)
ps | $BB grep jmcs
'")"
echo "$out"
# The hook is live only if init sees the bind mount and the running process is
# the wrapper's exec of jmcs.real (which LD_PRELOADs libcp_p2.so).
if grep -q '^missing' <<<"$out" || ! grep -q 'svc=running' <<<"$out" \
        || ! grep -q 'init_mounts=[1-9]' <<<"$out" || ! grep -q 'jmcs\.real' <<<"$out"; then
    echo "Error: jmcs hook not enabled (see output above). Returning jmcs to stock..." >&2
    bash ./restore_stock.sh >&2 || true
    exit 1
fi
echo "jmcs hook active (running jmcs.real with the hook preloaded)."
