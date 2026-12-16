#!/bin/sh
set -eu
repo=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
default_sdk="$repo/../../tool-cache/android-sdk"
if [ -d "$default_sdk" ]; then sdk_default="$default_sdk"; else sdk_default="$HOME/Android/r7c2-sdk"; fi
sdk=${CL_T111_SDK_ROOT:-"$sdk_default"}
platform="$sdk/platforms/android-17"
btv=${CL_T111_BUILD_TOOLS_VERSION:-36.1.0}
bt="$sdk/build-tools/$btv"
jhome=${JAVA_HOME:-"$HOME/.local/toolchains/temurin-17.0.20.1+1-aarch64/jdk-17.0.20.1+1/Contents/Home"}
out=${CL_T111_BUILD_DIR:-"$repo/build/cl-t111-nav-app-01"}
case "$out" in /*) ;; *) out="$repo/$out" ;; esac
case "$btv" in ''|*[!0-9.]*) echo 'Invalid build-tools version.' >&2; exit 2;; esac
[ ! -L "$repo/build" ] || { echo 'Build root is a symlink.' >&2; exit 2; }
mkdir -p "$repo/build"
parent=$(CDPATH='' cd -- "$(dirname -- "$out")" && pwd -P)
root=$(CDPATH='' cd -- "$repo/build" && pwd -P)
case "$parent" in "$root"|/tmp|/private/tmp) ;; *) echo 'Output must be a child of build/ or /tmp.' >&2; exit 2;; esac
case "$(basename -- "$out")" in cl-t111-nav-app|cl-t111-nav-app-*) ;; *) echo 'Invalid build output name.' >&2; exit 2;; esac
[ ! -e "$out" ] && [ ! -L "$out" ] || { echo 'Build output must be fresh.' >&2; exit 2; }
mkdir "$out"; chmod 700 "$out"
[ -f "$platform/android.jar" ] || { echo 'API17 android.jar unavailable.' >&2; exit 2; }
[ -x "$jhome/bin/javac" ] || { echo 'Pinned Java 17 toolchain unavailable.' >&2; exit 2; }
for tool in aapt d8 zipalign apksigner; do [ -x "$bt/$tool" ] || { echo "Missing $tool." >&2; exit 2; }; done
export JAVA_HOME="$jhome" PATH="$jhome/bin:$PATH"
mkdir "$out/classes" "$out/dex"
javac -source 1.7 -target 1.7 -Xlint:all -bootclasspath "$platform/android.jar" -d "$out/classes" \
 "$repo/android/src/main/java/org/claritylink/android/Api17SurfaceH264Decoder.java" \
 "$repo/src/claritylink-renderer/android-api17/NavigationDisplayProfile.java" \
 "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/H264StartupQueue.java" \
 "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/NavigationStreamState.java" \
 "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/NavigationVideoSession.java" \
 "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/NavigationPresentation.java" \
 "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/NavigationOnlyActivity.java"
classes=$(cd "$out/classes" && find . -type f -name '*.class' -print)
# Class paths are relative to the root so spaces in the repository path are safe.
# shellcheck disable=SC2086
(cd "$out/classes" && "$bt/d8" --min-api 17 --lib "$platform/android.jar" --output "$out/dex" $classes)
key="$out/debug.keystore"
"$jhome/bin/keytool" -genkeypair -keystore "$key" -storepass android -keypass android -alias clt111nav \
 -dname 'CN=ClarityLink Navigation Candidate' -keyalg RSA -keysize 2048 -validity 3650 >/dev/null 2>&1
unsigned="$out/navigation-unsigned.apk"; aligned="$out/navigation-aligned.apk"
"$bt/aapt" package -f -M "$repo/android/cl-t111-nav-app/AndroidManifest.xml" -I "$platform/android.jar" -F "$unsigned"
(cd "$out/dex" && "$bt/aapt" add "$unsigned" classes.dex >/dev/null)
"$bt/zipalign" -f 4 "$unsigned" "$aligned"
"$bt/apksigner" sign --ks "$key" --ks-pass pass:android --key-pass pass:android --ks-key-alias clt111nav \
 --min-sdk-version 17 --v1-signing-enabled true --v2-signing-enabled false --v3-signing-enabled false \
 --out "$out/claritylink-navigation.apk" "$aligned"
"$bt/apksigner" verify --min-sdk-version 17 "$out/claritylink-navigation.apk"
"$bt/aapt" dump badging "$out/claritylink-navigation.apk" > "$out/badging.txt"
"$bt/aapt" dump permissions "$out/claritylink-navigation.apk" > "$out/permissions.txt"
 "$bt/aapt" dump xmltree "$out/claritylink-navigation.apk" AndroidManifest.xml > "$out/manifest-tree.txt"
python3 - "$out/claritylink-navigation.apk" "$out/permissions.txt" "$out/manifest-tree.txt" <<'PY'
import sys, zipfile
apk, perms, manifest = sys.argv[1:]
with zipfile.ZipFile(apk) as z:
 names=z.namelist()
 core={'AndroidManifest.xml','classes.dex','META-INF/MANIFEST.MF'}
 signatures=[x for x in names if x.startswith('META-INF/') and (x.endswith('.SF') or x.endswith('.RSA'))]
 if set(names) - core - set(signatures) or 'AndroidManifest.xml' not in names or 'classes.dex' not in names:
  raise SystemExit('unexpected APK entries: %r'%names)
 if not any(x.startswith('META-INF/') and x.endswith('.SF') for x in names) or not any(x.startswith('META-INF/') and x.endswith('.RSA') for x in names):
  raise SystemExit('APK signing metadata is incomplete')
 dex=z.read('classes.dex')
 if any(x in dex for x in (b'Simulator',b'Music',b'type111-blue',b'type110-red',b'Fixture')):
  raise SystemExit('lab, music, or fixture reference in APK')
if any(x.startswith('uses-permission:') for x in open(perms,encoding='utf-8')):
 raise SystemExit('APK must request no permissions')
tree=open(manifest,encoding='utf-8').read()
if 'android:minSdkVersion(0x0101020c)=(type 0x10)0x11' not in tree or 'android:targetSdkVersion(0x01010270)=(type 0x10)0x11' not in tree:
 raise SystemExit('APK min and target SDK must be API 17')
if tree.count('android:enabled(0x0101000e)=(type 0x12)0x0') != 2:
 raise SystemExit('APK application and activity must remain disabled')
PY
shasum -a 256 "$out/claritylink-navigation.apk"
echo "APK=$out/claritylink-navigation.apk"
echo 'MANIFEST=API17; permissions=none; app_enabled=false; activity_enabled=false; source_set=navigation-only'
