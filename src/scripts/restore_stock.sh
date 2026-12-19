#!/bin/bash
# Returns jmcs to stock until the next boot: marks /dev/.cl_stock (tmpfs, so a
# restart clears it; jmcs_launcher.sh honors it), removes any bind mount and
# restarts jmcs. Add --remove-persistence to also put the stock binary back at
# /system/bin/jmcs and restore the original install-recovery2.sh, and
# --uninstall-module to remove cn.autohack.coolui (reboot afterwards).
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_connect
SU="$(su_master)"

hu "$SU '
touch /dev/.cl_stock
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
            if [[ "$(hu_su "[ -f /system/bin/jmcs.stock ] && echo yes")" == "yes" ]]; then
                stock_sum="$(hu_su "$BB sha256sum /system/bin/jmcs.stock" | awk '{print $1}')"
                if [[ "$stock_sum" != "$CLARITY_JMCS_SHA256" ]]; then
                    echo "Error: /system/bin/jmcs.stock is not the stock binary; left as is." >&2; exit 1
                fi
                hu_su "mount -o remount,rw /system && mv /system/bin/jmcs.stock /system/bin/jmcs; mount -o remount,ro /system" >/dev/null
                [[ "$(hu_su "$BB sha256sum /system/bin/jmcs" | awk '{print $1}')" == "$CLARITY_JMCS_SHA256" ]] \
                    || { echo "Error: stock /system/bin/jmcs not verified after restore" >&2; exit 1; }
                echo "restored stock /system/bin/jmcs (launcher removed)"
            fi
            out="$(hu_su "if [ ! -f /data/local/tmp/install-recovery2.sh.orig ]; then $BB grep -q ClarityLink /system/etc/install-recovery2.sh && echo no backup || echo clean install-recovery2.sh; exit 0; fi
mount -o remount,rw /system
cp /data/local/tmp/install-recovery2.sh.orig /system/etc/install-recovery2.sh.tmp
chmod 755 /system/etc/install-recovery2.sh.tmp
chown root:shell /system/etc/install-recovery2.sh.tmp
mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
mount -o remount,ro /system
echo restored install-recovery2.sh")"
            echo "$out"
            grep -qE '^(restored|clean) install-recovery2.sh' <<<"$out" || { echo "Error: restore failed" >&2; exit 1; }
            ;;
        --uninstall-module)
            hu "pm uninstall cn.autohack.coolui" | grep -q '^Success' || echo "Note: module was not installed"
            echo "Module removed. Reinstall any backed-up coolui APK if you had one, then reboot."
            ;;
        *) echo "unknown option $arg" >&2; exit 1 ;;
    esac
done
