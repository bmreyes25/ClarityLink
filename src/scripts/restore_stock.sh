#!/bin/bash
# Returns jmcs to stock immediately: removes the bind mount and restarts jmcs.
# Add --remove-persistence to also restore the original install-recovery2.sh,
# and --uninstall-module to remove cn.autohack.coolui (reboot afterwards).
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_connect
SU="$(su_master)"

hu "$SU '
setprop ctl.stop jmcs
sleep 2
$BB umount /system/bin/jmcs 2>/dev/null
setprop ctl.start jmcs
sleep 3
echo svc=\$(getprop init.svc.jmcs)
mount | $BB grep jmcs || echo no_bind_mounts
'"

for arg in "$@"; do
    case "$arg" in
        --remove-persistence)
            out="$(hu_su "[ -f /data/local/tmp/install-recovery2.sh.orig ] || { echo no backup; exit 1; }
mount -o remount,rw /system
cp /data/local/tmp/install-recovery2.sh.orig /system/etc/install-recovery2.sh.tmp
chmod 755 /system/etc/install-recovery2.sh.tmp
chown root:shell /system/etc/install-recovery2.sh.tmp
mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
mount -o remount,ro /system
echo restored install-recovery2.sh")"
            echo "$out"
            grep -q '^restored install-recovery2.sh' <<<"$out" || { echo "Error: restore failed" >&2; exit 1; }
            ;;
        --uninstall-module)
            hu "pm uninstall cn.autohack.coolui" | grep -q '^Success' || echo "Note: module was not installed"
            echo "Module removed. Reinstall any backed-up coolui APK if you had one, then reboot."
            ;;
        *) echo "unknown option $arg" >&2; exit 1 ;;
    esac
done
