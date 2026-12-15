#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."

if [[ "${CLARITY_T111_DEPLOY_APPROVED:-}" != "YES" ]]; then
    echo "Blocked: this feasibility branch is offline-only; no Clarity deployment is authorized." >&2
    exit 2
fi
HU="${CLARITY_HU_ADDR:?Set the exact previously authorized Clarity ADB endpoint.}"
CLARITY_JMCS="${CLARITY_JMCS:?Set the archived 1.F1A2.45 Clarity JMCS ELF path.}"
CLARITY_JMCS_SHA256="${CLARITY_JMCS_SHA256:?Set the exact digest from the private archive index.}"
PROFILE_CFG="${CLARITY_T111_PROFILE_CFG:-scripts/cl_t111_profile.cfg}"
if [[ ! "$CLARITY_JMCS_SHA256" =~ ^[0-9a-fA-F]{64}$ ]]; then
    echo "Invalid Clarity JMCS SHA-256." >&2
    exit 2
fi
if [[ -z "${MAC_IP:-}" ]]; then
    echo "Set MAC_IP to the host address already reachable from the exact HU endpoint." >&2
    exit 2
fi
python3 - "$PROFILE_CFG" << 'PY'
import sys
from pathlib import Path
values = {}
for line in Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
    line = line.strip()
    if line and not line.startswith("#") and "=" in line:
        key, value = line.split("=", 1)
        values[key.strip()] = value.strip()
required = ("displayId", "logicalWidth", "logicalHeight", "videoWidth", "videoHeight",
            "physicalWidthMm", "physicalHeightMm", "maxFPS", "safeX", "safeY",
            "safeWidth", "safeHeight", "navigationPage", "turnByTurnPage")
try:
    n = {key: int(values[key]) for key in required}
except (KeyError, ValueError):
    raise SystemExit("Clarity display profile is incomplete or has invalid numbers")
if values.get("enabled", "false").lower() != "true":
    raise SystemExit("Clarity display profile is disabled until physical aperture and safe area are measured")
if (n["displayId"] != 1 or n["logicalWidth"] != 800 or n["logicalHeight"] != 480 or
        n["videoWidth"] <= 0 or n["videoHeight"] <= 0 or n["physicalWidthMm"] <= 0 or
        n["physicalHeightMm"] <= 0 or n["maxFPS"] <= 0 or n["safeWidth"] <= 0 or
        n["safeHeight"] <= 0 or n["safeX"] < 0 or n["safeY"] < 0 or
        n["safeX"] + n["safeWidth"] > n["videoWidth"] or
        n["safeY"] + n["safeHeight"] > n["videoHeight"]):
    raise SystemExit("Clarity display profile does not pass logical/physical bounds checks")
PY
PORT="${HTTP_PORT:-8765}"

echo "[1/5] Building for the hash-pinned archived Clarity JMCS and API17..."
export CLARITY_JMCS_SHA256
CLARITY_JMCS="$CLARITY_JMCS" bash native/build.sh
bash xposed/build.sh

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"; kill "${SRV_PID:-0}" 2>/dev/null || true' EXIT
cp native/build/libcl_t111.so "$STAGE/"
cp native/build/cl_t111_jmcs.profile "$STAGE/"
cp xposed/build/clarity-t111.apk "$STAGE/"
cp xposed/build/cl_t111_ui.jar "$STAGE/"
cp scripts/jmcs_wrapper.sh "$STAGE/jmcs_clarity_wrapper.sh"
cp "$PROFILE_CFG" "$STAGE/cl_t111_profile.cfg"
cp scripts/np_style.cfg "$STAGE/cl_t111_np_style.cfg"
if [[ -f cl_t111_info_override.bin ]]; then
    cp cl_t111_info_override.bin "$STAGE/"
fi

python3 -m http.server "$PORT" --directory "$STAGE" >/dev/null 2>&1 &
SRV_PID=$!
sleep 1

echo "[2/5] Binding ADB to the explicitly supplied HU endpoint..."
adb connect "$HU"
BUILD_ID="$(adb -s "$HU" shell getprop ro.build.display.id | tr -d '\r')"
if [[ "$BUILD_ID" != *1.F1A2.45* ]]; then
    echo "Blocked: Clarity firmware identity did not match the reviewed 1.F1A2.45 target." >&2
    exit 2
fi
if adb -s "$HU" shell pm list packages | tr -d '\r' | rg -q '^package:cn\.autohack\.coolui$'; then
    echo "Blocked: cn.autohack.coolui already exists; back it up and review its replacement first." >&2
    exit 2
fi

echo "[3/5] Verifying stock JMCS before staging any files..."
adb -s "$HU" shell "su -c '/system/xbin/busybox sha256sum /system/bin/jmcs'" > "$STAGE/target-jmcs.sha256"
DEVICE_SHA="$(awk '{print tolower($1)}' "$STAGE/target-jmcs.sha256")"
if [[ "$DEVICE_SHA" != "${CLARITY_JMCS_SHA256,,}" ]]; then
    echo "Blocked: target /system/bin/jmcs digest differs from the reviewed Clarity archive." >&2
    exit 2
fi
adb -s "$HU" shell "su -c 'cp /system/bin/jmcs /data/local/tmp/jmcs.real && chmod 755 /data/local/tmp/jmcs.real'"
adb -s "$HU" shell "su -c '/system/xbin/busybox wget -T 5 -O /data/local/tmp/libcl_t111.so.new http://$MAC_IP:$PORT/libcl_t111.so && /system/xbin/busybox wget -T 5 -O /data/local/tmp/cl_t111_jmcs.profile.new http://$MAC_IP:$PORT/cl_t111_jmcs.profile && /system/xbin/busybox wget -T 5 -O /data/local/tmp/jmcs_clarity_wrapper.sh.new http://$MAC_IP:$PORT/jmcs_clarity_wrapper.sh && /system/xbin/busybox wget -T 5 -O /data/local/tmp/clarity-t111.apk.new http://$MAC_IP:$PORT/clarity-t111.apk && /system/xbin/busybox wget -T 5 -O /data/local/tmp/cl_t111_ui.jar.new http://$MAC_IP:$PORT/cl_t111_ui.jar && /system/xbin/busybox wget -T 5 -O /data/local/tmp/cl_t111_profile.cfg.new http://$MAC_IP:$PORT/cl_t111_profile.cfg && /system/xbin/busybox wget -T 5 -O /data/local/tmp/cl_t111_np_style.cfg.new http://$MAC_IP:$PORT/cl_t111_np_style.cfg && mv /data/local/tmp/libcl_t111.so.new /data/local/tmp/libcl_t111.so && mv /data/local/tmp/cl_t111_jmcs.profile.new /data/local/tmp/cl_t111_jmcs.profile && mv /data/local/tmp/jmcs_clarity_wrapper.sh.new /data/local/tmp/jmcs_clarity_wrapper.sh && mv /data/local/tmp/clarity-t111.apk.new /data/local/tmp/clarity-t111.apk && mv /data/local/tmp/cl_t111_ui.jar.new /data/local/tmp/cl_t111_ui.jar && mv /data/local/tmp/cl_t111_profile.cfg.new /data/local/tmp/cl_t111_profile.cfg && mv /data/local/tmp/cl_t111_np_style.cfg.new /data/local/tmp/cl_t111_np_style.cfg && chmod 755 /data/local/tmp/libcl_t111.so /data/local/tmp/jmcs_clarity_wrapper.sh && chmod 644 /data/local/tmp/clarity-t111.apk /data/local/tmp/cl_t111_jmcs.profile /data/local/tmp/cl_t111_ui.jar /data/local/tmp/cl_t111_profile.cfg /data/local/tmp/cl_t111_np_style.cfg'"

if [[ -f "$STAGE/cl_t111_info_override.bin" ]]; then
    adb -s "$HU" shell "su -c '/system/xbin/busybox wget -T 5 -O /data/local/tmp/cl_t111_info_override.bin http://$MAC_IP:$PORT/cl_t111_info_override.bin && chmod 644 /data/local/tmp/cl_t111_info_override.bin'"
fi

echo "[4/5] Installing the Xposed module without replacing an existing package..."
adb -s "$HU" shell "pm install /data/local/tmp/clarity-t111.apk"
echo "[5/5] Enabling the temporary bind-mount under the pinned firmware guard..."
bash scripts/enable_jmcs_hook.sh
echo "Staged only for the exact 1.F1A2.45 digest. The optional boot-persistence script was not run."
