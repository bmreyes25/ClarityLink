#!/bin/bash
set -euo pipefail
if [[ "${CLARITY_T111_RESTORE_APPROVED:-}" != "YES" ]]; then
    echo "Set CLARITY_T111_RESTORE_APPROVED=YES after binding the exact Clarity endpoint." >&2
    exit 2
fi
HU="${CLARITY_HU_ADDR:?Set the exact previously authorized Clarity ADB endpoint.}"
adb connect "$HU"
adb -s "$HU" shell "su -mm -c '
setprop ctl.stop jmcs
sleep 2
/system/xbin/busybox umount /system/bin/jmcs 2>/dev/null || true
setprop ctl.start jmcs
sleep 3
echo svc=\$(getprop init.svc.jmcs)
mount | /system/xbin/busybox grep /system/bin/jmcs || echo stock_path_active
'"
