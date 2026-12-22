#!/bin/bash
# Checks the built module APK: entry point present, only project classes in
# the DEX (Xposed stubs and the music player must not be packaged), API 17
# min SDK, v1 signature (Android 4.2 verifies only JAR signing).
set -euo pipefail
cd "$(dirname "$0")/.."
source src/scripts/toolchain.sh
tools="$BUILD_TOOLS"
APK=src/xposed/build/coolui-s111.apk
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

[[ "$(unzip -p "$APK" assets/xposed_init | tr -d '\r\n')" == "dev.autohack.cluster111.Cluster111Hook" ]] \
    || { echo "FAIL: xposed_init entry"; exit 1; }
unzip -q -o "$APK" classes.dex -d "$work"
"$tools/dexdump" "$work/classes.dex" | awk -F"'" '/Class descriptor/{print $2}' | sort > "$work/classes"
if grep -v '^Ldev/autohack/cluster111/' "$work/classes"; then echo "FAIL: foreign classes packaged"; exit 1; fi
if grep -Ei 'NowPlaying|OverlayRenderer' "$work/classes"; then echo "FAIL: music player classes packaged"; exit 1; fi
if grep -Ei 'PopupSuppressor' "$work/classes"; then echo "FAIL: factory popup suppression packaged"; exit 1; fi
# Only hooks: Application.attach, MainScreenControl.showMainScreenCommon, ContentsVoicePortal.onRecognizeStateChangeForCarPlay,
# Activity.onResume/onPause in the factory camera app only (CameraGuard, issue #234; one call site, used twice),
# and RemoteCallbackList.beginBroadcast/finishBroadcast in three factory service processes only (BroadcastGuard).
hooks="$("$tools/dexdump" -d "$work/classes.dex" | grep -c 'XposedBridge;.hookMethod' || true)"
[[ "$hooks" == "6" ]] || { echo "FAIL: expected 6 hookMethod call sites, found $hooks"; exit 1; }
grep -q 'Ldev/autohack/cluster111/Cluster111Hook;' "$work/classes" || { echo "FAIL: entry class missing"; exit 1; }
"$tools/aapt" dump badging "$APK" | grep -q "sdkVersion:'17'" || { echo "FAIL: minSdk"; exit 1; }
"$tools/aapt" dump badging "$APK" | grep -q "package: name='cn.autohack.coolui'" || { echo "FAIL: package"; exit 1; }
"$tools/apksigner" verify --min-sdk-version 17 -v "$APK" 2>/dev/null | grep -q "v1 scheme (JAR signing): true" \
    || { echo "FAIL: v1 signature"; exit 1; }
echo "PASS: $(wc -l < "$work/classes" | tr -d ' ') project classes, entry point, API 17, package, v1 signature"
