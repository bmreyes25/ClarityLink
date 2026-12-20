#!/bin/bash
# Builds build/coolui-s111.apk (Xposed module for the Clarity externaldisplay).
set -euo pipefail
cd "$(dirname "$0")"
source ../scripts/toolchain.sh
tools="$BUILD_TOOLS"
platform="$PLATFORM_JAR"
[[ -n "${JAVA_HOME:-}" ]] && export PATH="$JAVA_HOME/bin:$PATH"
KEYSTORE="${CLARITYLINK_KEYSTORE:-$CLARITYLINK_PRIVATE_DIR/module.keystore}"

[[ -n "$tools" && -n "$platform" ]] || { echo "Error: set ANDROID_SDK_ROOT (build-tools + platforms/android-17)" >&2; exit 1; }
for f in "$tools/d8" "$tools/aapt2" "$tools/zipalign" "$tools/apksigner" "$platform"; do
    [[ -e "$f" ]] || { echo "Error: missing $f" >&2; exit 1; }
done

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/api" "$work/classes" "$work/dex" build

javac -nowarn --release 8 -d "$work/api" api/de/robv/android/xposed/*.java \
    api/de/robv/android/xposed/callbacks/*.java
javac -Xlint:all,-options,-deprecation -Werror --release 8 -classpath "$platform:$work/api" \
    -d "$work/classes" src/dev/autohack/cluster111/*.java

# The Xposed API stubs are compile-time only; Honda Hack's XposedBridge provides them.
classes=()
while IFS= read -r -d '' c; do classes+=("$c"); done < <(find "$work/classes" -name '*.class' -print0)
"$tools/d8" --min-api 17 --lib "$platform" --classpath "$work/api" \
    --output "$work/dex" "${classes[@]}"
# Version from ../../VERSION (MAJOR.MINOR.PATCH): versionName claritylink-X.Y.Z, versionCode X*10000+Y*100+Z.
version="$(tr -d '[:space:]' < ../../VERSION)"
[[ "$version" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)$ ]] || { echo "Error: VERSION must be MAJOR.MINOR.PATCH" >&2; exit 1; }
code=$(( BASH_REMATCH[1] * 10000 + BASH_REMATCH[2] * 100 + BASH_REMATCH[3] ))
"$tools/aapt2" link -I "$platform" --manifest AndroidManifest.xml -A assets -o "$work/unsigned.apk" \
    --version-name "claritylink-$version" --version-code "$code" --replace-version
(cd "$work/dex" && zip -q "$work/unsigned.apk" classes.dex)
"$tools/zipalign" -f 4 "$work/unsigned.apk" "$work/aligned.apk"

# The signing key lives outside the repository. Keep it: Android only accepts
# updates signed with the same key (otherwise uninstall the module first).
if [[ ! -f "$KEYSTORE" ]]; then
    mkdir -p "$(dirname "$KEYSTORE")" && chmod 700 "$(dirname "$KEYSTORE")"
    keytool -genkeypair -keystore "$KEYSTORE" -storepass android -keypass android \
        -alias module -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=ClarityLink module"
fi
"$tools/apksigner" sign --min-sdk-version 17 --v1-signing-enabled true --ks "$KEYSTORE" \
    --ks-pass pass:android --ks-key-alias module --out build/coolui-s111.apk "$work/aligned.apk"
"$tools/apksigner" verify --min-sdk-version 17 build/coolui-s111.apk
ls -lh build/coolui-s111.apk
