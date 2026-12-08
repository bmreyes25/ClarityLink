#!/usr/bin/env bash
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -L)"
out="${1:?fresh output directory required}"
case "$out" in /*) ;; *) out="$repo/$out" ;; esac
[[ ! -e "$out" ]] || { echo "Output directory must not exist: $out" >&2; exit 2; }
sdk="${CL_IMP_03_SDK_ROOT:-}"
[[ -n "$sdk" ]] || { echo 'Set CL_IMP_03_SDK_ROOT to the USB-contained API17 SDK.' >&2; exit 2; }
platform="$sdk/platforms/android-17"
tools="$sdk/build-tools/${CL_IMP_03_BUILD_TOOLS_VERSION:-36.1.0}"
[[ -f "$platform/android.jar" ]] || { echo "API17 android.jar unavailable: $platform" >&2; exit 2; }
for tool in aapt d8 zipalign apksigner; do
  [[ -x "$tools/$tool" ]] || { echo "Missing build tool: $tools/$tool" >&2; exit 2; }
done

mkdir -p "$out"
case "$(cd "$out" && pwd -P)" in
  "/Volumes/ClarityLink USB Drive"/*) ;;
  *) echo 'Build output must resolve beneath the ClarityLink USB volume.' >&2; exit 3 ;;
esac
mkdir -p "$out/classes" "$out/dex" "$out/assets"
sources=(
  "$repo/android/src/main/java/org/claritylink/android/DisplayPolicy.java"
  "$repo/android/src/main/java/org/claritylink/android/SecondaryDisplayHost.java"
  "$repo/android/src/main/java/org/claritylink/android/IndependentDisplayWindowHost.java"
  "$repo/android/src/main/java/org/claritylink/android/TextureViewVideoOutput.java"
  "$repo/android/src/main/java/org/claritylink/android/Api17SurfaceH264Decoder.java"
  "$repo/android/src/test/java/org/claritylink/android/TextureViewHostTestActivity.java"
  "$repo/android/src/test/java/org/claritylink/android/TextureViewVideoOutputLifecycleTest.java"
  "$repo/android/src/test/java/org/claritylink/android/SecondaryDisplayHostTextureViewHostTest.java"
  "$repo/android/src/test/java/org/claritylink/android/IndependentDisplayWindowHostTest.java"
)
cp "$repo/tests/fixtures/cl-imp-08/type111-blue-32x32.h264.b64" \
  "$out/assets/type111-blue-32x32.h264.b64"
"${JAVAC:-javac}" -source 1.7 -target 1.7 -Xlint:all \
  -bootclasspath "$platform/android.jar" -d "$out/classes" "${sources[@]}"
classfiles=()
while IFS= read -r -d '' path; do classfiles+=("$path"); done < <(find "$out/classes" -name '*.class' -print0)
"$tools/d8" --min-api 17 --lib "$platform/android.jar" --output "$out/dex" "${classfiles[@]}"
"$tools/aapt" package -f -M "$repo/android/cl-honda-111-textureview-test/AndroidManifest.xml" \
  -I "$platform/android.jar" -A "$out/assets" -F "$out/unsigned.apk"
(cd "$out/dex" && "$tools/aapt" add "$out/unsigned.apk" classes.dex >/dev/null)
"$tools/zipalign" -f 4 "$out/unsigned.apk" "$out/aligned.apk"
"${KEYTOOL:-keytool}" -genkeypair -keystore "$out/test-debug.keystore" \
  -storepass android -keypass android -alias cl46hosttest \
  -dname 'CN=ClarityLink Texture Host Offline Test' -keyalg RSA -keysize 2048 \
  -validity 3650 >/dev/null 2>&1
"$tools/apksigner" sign --ks "$out/test-debug.keystore" --ks-pass pass:android \
  --key-pass pass:android --ks-key-alias cl46hosttest --min-sdk-version 17 \
  --v1-signing-enabled true --v2-signing-enabled false --v3-signing-enabled false \
  --out "$out/claritylink-texture-host-test.apk" "$out/aligned.apk"
"$tools/apksigner" verify --min-sdk-version 17 "$out/claritylink-texture-host-test.apk"
if "$tools/aapt" dump permissions "$out/claritylink-texture-host-test.apk" | grep -q 'uses-permission'; then
  echo 'The offline host test APK must request no permissions.' >&2; exit 4
fi
shasum -a 256 "$out/claritylink-texture-host-test.apk"
echo "CL_T111_TEXTURE_HOST_TEST_APK_BUILT $out/claritylink-texture-host-test.apk"
