#!/bin/bash
set -euo pipefail
if [[ "${CLARITY_T111_DEPLOY_APPROVED:-}" != "YES" ]]; then
    echo "Blocked: deployment is offline-only for this feasibility checkpoint." >&2
    exit 2
fi
HU="${CLARITY_HU_ADDR:?Set the exact previously authorized Clarity ADB endpoint.}"
adb connect "$HU"
BUILD_ID="$(adb -s "$HU" shell getprop ro.build.display.id | tr -d '\r')"
if [[ "$BUILD_ID" != *1.F1A2.45* ]]; then
    echo "Blocked: firmware identity did not match the reviewed Clarity target." >&2
    exit 2
fi
adb -s "$HU" shell "su -mm -c '
set -e
PROFILE=/data/local/tmp/cl_t111_jmcs.profile
EXPECTED=\$(/system/xbin/busybox awk -F= "{print \\$2}" \$PROFILE)
STOCK_SHA=\$(/system/xbin/busybox sha256sum /data/local/tmp/jmcs.real | /system/xbin/busybox awk "{print \\$1}")
LIVE_SHA=\$(/system/xbin/busybox sha256sum /system/bin/jmcs | /system/xbin/busybox awk "{print \\$1}")
if [ -z \"\$EXPECTED\" ] || [ \"\$STOCK_SHA\" != \"\$EXPECTED\" ] || [ \"\$LIVE_SHA\" != \"\$EXPECTED\" ]; then
    echo Clarity JMCS digest check failed
    exit 3
fi
setprop ctl.stop jmcs
sleep 2
/system/xbin/busybox umount /system/bin/jmcs 2>/dev/null || true
/system/xbin/busybox mount --bind /data/local/tmp/jmcs_clarity_wrapper.sh /system/bin/jmcs
setprop ctl.start jmcs
sleep 3
echo svc=\$(getprop init.svc.jmcs)
ps | /system/xbin/busybox grep jmcs
'"
