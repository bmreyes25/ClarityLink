#!/usr/bin/env bash
set -euo pipefail
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
out="${1:?fresh output directory required}"
case "$out" in /*) ;; *) out="$repo/$out" ;; esac
[[ ! -e "$out" ]] || { echo "Output directory must not exist: $out" >&2; exit 2; }
usb_root="/Volumes/ClarityLink USB Drive"
case "$repo" in "$usb_root"/*) ;; *) echo 'Repository must be on the ClarityLink USB volume.' >&2; exit 3 ;; esac
out_parent="$(dirname "$out")"
[[ "$out_parent" == "$repo/build" ]] || {
  echo 'Build output must be a fresh direct child of this USB worktree build/ directory.' >&2; exit 3;
}
[[ ! -L "$repo/build" ]] || { echo 'Build output root cannot be a symlink.' >&2; exit 3; }
mkdir -p "$repo/build"
[[ "$(cd "$repo/build" && pwd -P)" == "$repo/build" ]] || {
  echo 'Build output must resolve inside the USB worktree.' >&2; exit 3;
}
studio_root="${CL_STUDIO_ROOT:-/Volumes/ClarityLink USB Drive/ClarityLinkStudio}"
sdk="${CL_IMP_03_SDK_ROOT:-${ANDROID_SDK_ROOT:-$studio_root/tool-cache/android-sdk}}"
platform="$sdk/platforms/android-17"
build_tools_version="${CL_IMP_03_BUILD_TOOLS_VERSION:-36.1.0}"
tools="$sdk/build-tools/$build_tools_version"
[[ -f "$platform/android.jar" ]] || { echo "API17 android.jar unavailable: $platform" >&2; exit 2; }
sdk_real="$(cd "$sdk" && pwd -P)" || { echo "API17 SDK directory unavailable: $sdk" >&2; exit 2; }
case "$sdk_real" in "$usb_root"/*) ;; *) echo 'Android SDK must remain on the ClarityLink USB volume.' >&2; exit 3 ;; esac
for tool in aapt d8 zipalign apksigner; do
  [[ -x "$tools/$tool" ]] || { echo "Missing build tool: $tools/$tool" >&2; exit 2; }
done

mkdir -p "$out/classes" "$out/dex"
sources=(
  "$repo/android/src/main/java/org/claritylink/android/TextureViewVideoOutput.java"
  "$repo/android/src/test/java/org/claritylink/android/TextureViewHostTestActivity.java"
  "$repo/android/src/test/java/org/claritylink/android/TextureViewVideoOutputLifecycleTest.java"
)
"${JAVAC:-javac}" -source 1.7 -target 1.7 -Xlint:all \
  -bootclasspath "$platform/android.jar" -d "$out/classes" "${sources[@]}"
classfiles=()
while IFS= read -r -d '' path; do classfiles+=("$path"); done \
  < <(find "$out/classes" -name '*.class' -print0)
(( ${#classfiles[@]} > 0 )) || { echo 'No test classes were compiled.' >&2; exit 4; }
"$tools/d8" --min-api 17 --lib "$platform/android.jar" --output "$out/dex" \
  "${classfiles[@]}"
"$tools/aapt" package -f -M "$repo/android/cl-honda-111-textureview-test/AndroidManifest.xml" \
  -I "$platform/android.jar" -F "$out/unsigned.apk"
(cd "$out/dex" && "$tools/aapt" add "$out/unsigned.apk" classes.dex >/dev/null)
"$tools/zipalign" -f 4 "$out/unsigned.apk" "$out/aligned.apk"
"${KEYTOOL:-keytool}" -genkeypair -keystore "$out/test-debug.keystore" \
  -storepass android -keypass android -alias texturetest \
  -dname 'CN=ClarityLink TextureView Offline Test' -keyalg RSA -keysize 2048 \
  -validity 3650 >/dev/null 2>&1
"$tools/apksigner" sign --ks "$out/test-debug.keystore" --ks-pass pass:android \
  --key-pass pass:android --ks-key-alias texturetest --min-sdk-version 17 \
  --v1-signing-enabled true --v2-signing-enabled false --v3-signing-enabled false \
  --out "$out/claritylink-textureview-test.apk" "$out/aligned.apk"
"$tools/apksigner" verify --min-sdk-version 17 "$out/claritylink-textureview-test.apk"
if "$tools/aapt" dump permissions "$out/claritylink-textureview-test.apk" | grep -q 'uses-permission'; then
  echo 'The TextureView test APK must request no permissions.' >&2; exit 3
fi
sha256sum "$out/claritylink-textureview-test.apk" 2>/dev/null || \
  shasum -a 256 "$out/claritylink-textureview-test.apk"
echo "CL_HONDA_111_TEXTUREVIEW_TEST_APK_BUILT $out/claritylink-textureview-test.apk"
