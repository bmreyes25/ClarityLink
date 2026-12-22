#!/bin/bash
# Builds and installs ClarityLink on a Clarity head unit (1.F1A2.45 only).
#   HU_ADDR=<ip>:5555 src/scripts/deploy.sh
# Files go over adb push (no HTTP server on the LAN). Set PUSH_MODE=http with
# MAC_IP to use upstream's busybox-wget path if adb push is refused.
set -euo pipefail
cd "$(dirname "$0")/.."
source scripts/common.sh

echo "[1/6] Building native hook and Xposed module..."
bash native/build.sh
bash xposed/build.sh

echo "[2/6] Preflight (firmware and stock jmcs digest)..."
clarity_preflight

STAGE="$(mktemp -d)"
SRV_PID=""
cleanup() { rm -rf "$STAGE"; if [[ -n "$SRV_PID" ]]; then kill "$SRV_PID" 2>/dev/null || true; fi; }
trap cleanup EXIT
cp native/build/libcp_p2.so xposed/build/coolui-s111.apk "$STAGE/"
cp scripts/jmcs_wrapper.sh "$STAGE/jmcs_p2_wrapper.sh"
cp scripts/cl_conserve.sh "$STAGE/cl_conserve.sh"
cp scripts/cl_bootlog.sh "$STAGE/cl_bootlog.sh"
cp scripts/cl_watchdog.sh "$STAGE/cl_watchdog.sh"
cp scripts/cl_usbwake.sh "$STAGE/cl_usbwake.sh"
cp ../VERSION "$STAGE/claritylink.version"
[[ -f "$CLARITYLINK_PRIVATE_DIR/cp_info_override.bin" ]] && cp "$CLARITYLINK_PRIVATE_DIR/cp_info_override.bin" "$STAGE/"
[[ -f scripts/np_style.cfg ]] && cp scripts/np_style.cfg "$STAGE/"

echo "[3/6] Backing up stock jmcs and any existing coolui APK..."
echo "  - stock jmcs -> /data/local/tmp/jmcs.real (13 MB copy on first run)"
hu_su "[ -f /data/local/tmp/jmcs.real ] || { $BB cp /system/bin/jmcs /data/local/tmp/jmcs.real && chmod 755 /data/local/tmp/jmcs.real; }; echo copy_step_done"
real_sum="$(hu_su "$BB sha256sum /data/local/tmp/jmcs.real" | awk '{print $1}')"
if [[ "$real_sum" != "$CLARITY_JMCS_SHA256" ]]; then
    echo "Error: /data/local/tmp/jmcs.real is not the stock jmcs (sha256 ${real_sum:-unreadable}); removing it." >&2
    hu_su "rm -f /data/local/tmp/jmcs.real"
    exit 1
fi
echo "  - jmcs.real verified"

# Back up a coolui only if it is someone else's add-on, not this module.
echo "  - checking for another coolui add-on"
coolui_ver="$(hu "dumpsys package cn.autohack.coolui" | grep -o 'versionName=[^ ]*' | head -n 1 || true)"
if [[ -n "$coolui_ver" && "$coolui_ver" != "versionName=clarity-1.0" ]]; then
    mkdir -p backups
    for n in 1 2; do
        [[ -f "backups/coolui-$n.apk" ]] && continue
        hu_su "[ -f /data/app/cn.autohack.coolui-$n.apk ] && cp /data/app/cn.autohack.coolui-$n.apk /data/local/tmp/coolui-backup.apk && chmod 644 /data/local/tmp/coolui-backup.apk" >/dev/null
        if "$ADB" -s "$HU" pull /data/local/tmp/coolui-backup.apk "backups/coolui-$n.apk" >/dev/null 2>&1; then
            echo "    saved existing coolui ($coolui_ver) to backups/coolui-$n.apk"
        fi
        hu_su "rm -f /data/local/tmp/coolui-backup.apk" >/dev/null
    done
else
    echo "    none to back up (${coolui_ver:-not installed})"
fi

echo "[4/6] Copying artifacts..."
if [[ "${PUSH_MODE:-adb}" == "http" ]]; then
    : "${MAC_IP:?set MAC_IP for PUSH_MODE=http}"
    PORT="${HTTP_PORT:-8765}"
    python3 -m http.server "$PORT" --bind "$MAC_IP" --directory "$STAGE" >/dev/null 2>&1 &
    SRV_PID=$!
    sleep 1
    for f in "$STAGE"/*; do
        b="$(basename "$f")"
        hu_su "$BB wget -T 5 -O /data/local/tmp/$b.new http://$MAC_IP:$PORT/$b && mv /data/local/tmp/$b.new /data/local/tmp/$b"
    done
else
    for f in "$STAGE"/*; do
        "$ADB" -s "$HU" push "$f" "/data/local/tmp/$(basename "$f").new" >/dev/null
        hu_su "mv /data/local/tmp/$(basename "$f").new /data/local/tmp/$(basename "$f")"
    done
fi
hu_su "chmod 755 /data/local/tmp/libcp_p2.so /data/local/tmp/jmcs_p2_wrapper.sh /data/local/tmp/cl_conserve.sh /data/local/tmp/cl_bootlog.sh /data/local/tmp/cl_watchdog.sh /data/local/tmp/cl_usbwake.sh
chmod 644 /data/local/tmp/coolui-s111.apk
[ -f /data/local/tmp/cp_info_override.bin ] && chmod 644 /data/local/tmp/cp_info_override.bin
[ -f /data/local/tmp/np_style.cfg ] && chmod 644 /data/local/tmp/np_style.cfg
rm -f /data/local/tmp/cp_disable
true"

echo "  - kill switch /data/local/tmp/cp_disable cleared: the hook runs from now on, and at every boot"
echo "    if boot persistence is installed. Re-create the file to keep the unit stock."

echo "[5/6] Installing Xposed module (cn.autohack.coolui)..."
install_out="$(hu "pm install -r /data/local/tmp/coolui-s111.apk || (pm uninstall cn.autohack.coolui && pm install /data/local/tmp/coolui-s111.apk)")"
echo "$install_out"
grep -q '^Success' <<<"$install_out" || { echo "Error: module install failed" >&2; exit 1; }

if [[ "$(hu_su "[ -f /system/bin/jmcs.stock ] && echo yes")" == "yes" ]]; then
    # Boot launcher installed: never restart jmcs here. A restart while the iPhone is
    # connected crashes the factory media stack (startup bug, docs/STABILITY.md).
    echo "[6/6] Boot launcher installed: the new hook loads at the next real restart."
    echo
    echo "Done. Restart the head unit (car off and locked ~10 min, or hold audio power until"
    echo "\"restart\"). Never use 'adb reboot': it leaves the center screen blank."
    exit 0
fi

echo "[6/6] Enabling jmcs bind-mount hook..."
bash scripts/enable_jmcs_hook.sh

echo
echo "Done. Power-cycle the car once after installing/updating the module so Honda Hack's"
echo "XposedBridge loads it (do not use 'adb reboot': it leaves the center screen blank),"
echo "then run src/scripts/enable_jmcs_hook.sh again, or make it permanent with"
echo "src/scripts/install_boot_persistence.sh."
