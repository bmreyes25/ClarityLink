#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
sdk="${ANDROID_SDK_ROOT:-/opt/homebrew/share/android-commandlinetools}"
tools="${ANDROID_BUILD_TOOLS:-$sdk/build-tools/36.0.0}"
platform="${ANDROID_PLATFORM_JAR:-$sdk/platforms/android-36/android.jar}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/api" "$work/classes" "$work/dex" "$work/uidex" build

javac --release 8 -d "$work/api" api/de/robv/android/xposed/*.java \
    api/de/robv/android/xposed/callbacks/*.java
javac --release 8 -classpath "$platform:$work/api" -d "$work/classes" src/dev/autohack/cluster111/*.java

# 1. Build hot-reloadable UI jar (OverlayRenderer only)
"$tools/d8" --min-api 17 --lib "$platform" --classpath "$work/classes" \
    --output "$work/uidex" "$work/classes/dev/autohack/cluster111/OverlayRenderer"*.class
rm -f build/cl_t111_ui.jar
python3 - "$work/uidex/classes.dex" "build/cl_t111_ui.jar" << 'EOF'
import sys, zipfile
with zipfile.ZipFile(sys.argv[2], "w", compression=zipfile.ZIP_DEFLATED) as zf:
    zf.write(sys.argv[1], "classes.dex")
EOF

# 2. Build host Xposed APK (excluding OverlayRenderer so DexClassLoader owns it)
rm -f "$work/classes/dev/autohack/cluster111/OverlayRenderer"*.class
"$tools/d8" --min-api 17 --lib "$platform" --classpath "$work/api" \
    --output "$work/dex" "$work/classes/dev/autohack/cluster111/"*.class
"$tools/aapt2" link -I "$platform" --manifest AndroidManifest.xml -A assets -o "$work/unsigned.apk"
(cd "$work/dex" && zip -q "$work/unsigned.apk" classes.dex)
"$tools/zipalign" -f 4 "$work/unsigned.apk" "$work/aligned.apk"
if [[ ! -f build/debug.keystore ]]; then
    keytool -genkeypair -keystore build/debug.keystore -storepass android -keypass android \
        -alias clarityt111 -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=ClarityLink Type111 Offline Test"
fi

"$tools/apksigner" sign --min-sdk-version 17 --ks build/debug.keystore \
    --ks-pass pass:android --ks-key-alias clarityt111 --out build/clarity-t111.apk "$work/aligned.apk"
"$tools/apksigner" verify --min-sdk-version 17 build/clarity-t111.apk
ls -lh build/clarity-t111.apk build/cl_t111_ui.jar
