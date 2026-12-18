#!/bin/bash
# Shared helpers for the Clarity scripts. Source it; do not run it.
# Every script that touches the head unit calls clarity_preflight first, which
# refuses to continue unless the unit is firmware 1.F1A2.45 with the archived
# jmcs binary (sha256 below). hook.c has the same guard at runtime.

CLARITY_BUILD_ID="1.F1A2.45"
CLARITY_JMCS_SHA256="cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232"
BB=/system/xbin/busybox
source "$(dirname "${BASH_SOURCE[0]}")/toolchain.sh"
if [[ -z "${ADB:-}" ]]; then
    if [[ -n "$SDK_ROOT" && -x "$SDK_ROOT/platform-tools/adb" ]]; then
        ADB="$SDK_ROOT/platform-tools/adb"
    else
        ADB=adb
    fi
fi

if [[ -z "${HU_ADDR:-}" ]]; then
    echo "Error: set HU_ADDR to the head unit's adb address, e.g. HU_ADDR=<ip>:5555" >&2
    exit 1
fi
HU="$HU_ADDR"

hu() { "$ADB" -s "$HU" shell "$@" | tr -d '\r'; }
hu_su() { hu "su -c '$1'"; }

clarity_connect() {
    "$ADB" connect "$HU" >/dev/null 2>&1 || true
    if ! "$ADB" -s "$HU" get-state >/dev/null 2>&1; then
        echo "Error: head unit $HU not reachable over adb" >&2
        exit 1
    fi
}

# Checks build id and the stock jmcs digest. The stock binary is
# /system/bin/jmcs before installation, or /data/local/tmp/jmcs.real after it
# (when /system/bin/jmcs is bind-mounted over by the wrapper).
clarity_preflight() {
    clarity_connect
    local build
    build="$(hu getprop ro.build.id)"
    if [[ "$build" != "$CLARITY_BUILD_ID" ]]; then
        echo "Error: head unit firmware is '$build', expected $CLARITY_BUILD_ID. Stopping." >&2
        exit 1
    fi
    local real_sum sys_sum
    real_sum="$(hu_su "[ -f /data/local/tmp/jmcs.real ] && $BB sha256sum /data/local/tmp/jmcs.real" | awk '{print $1}')"
    sys_sum="$(hu_su "$BB sha256sum /system/bin/jmcs" | awk '{print $1}')"
    if [[ "$real_sum" != "$CLARITY_JMCS_SHA256" && "$sys_sum" != "$CLARITY_JMCS_SHA256" ]]; then
        echo "Error: no jmcs on the head unit matches $CLARITY_JMCS_SHA256." >&2
        echo "  /system/bin/jmcs:        ${sys_sum:-unreadable}" >&2
        echo "  /data/local/tmp/jmcs.real: ${real_sum:-absent}" >&2
        exit 1
    fi
    if [[ -n "$real_sum" && "$real_sum" != "$CLARITY_JMCS_SHA256" ]]; then
        echo "Error: /data/local/tmp/jmcs.real exists but is not the stock binary. Stopping." >&2
        exit 1
    fi
    echo "Preflight OK: $CLARITY_BUILD_ID, stock jmcs verified."
}

# Root shell for mount changes that jmcs (started by init) must see. The unit's
# SuperSU-style su offers -mm (master mount namespace), but only when its daemon
# runs, and no daemonsu was found in the firmware archive. On Android 4.2 an adb
# root shell already shares init's mount namespace, so plain 'su -c' is the
# fallback. enable_jmcs_hook.sh verifies the result via /proc/1/mounts.
su_master() {
    if [[ "$(hu "su -mm -c 'echo mm_ok'" 2>/dev/null)" == *mm_ok* ]]; then
        echo "su -mm -c"
    else
        echo "su -c"
    fi
}
