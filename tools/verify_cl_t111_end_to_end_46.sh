#!/usr/bin/env bash
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
usb='/Volumes/ClarityLink USB Drive'
[[ "$repo" == "$usb"/* ]] || { echo 'Repository is not on the verified USB volume.' >&2; exit 2; }

studio_alias="${HOME%/}/ClarityLinkStudio"
[[ "$(cd "$studio_alias" && pwd -P)" == "$usb/ClarityLinkStudio" ]] || {
  echo 'Guarded no-space Studio alias does not resolve to the verified USB root.' >&2; exit 3;
}
export TMPDIR="$studio_alias/t"
export JAVA_HOME="$usb/ClarityLinkStudio/tool-cache/java17/jdk-17.0.21+9/Contents/Home"
export PATH="$JAVA_HOME/bin:$usb/ClarityLinkStudio/tool-cache/android-sdk/platform-tools:/opt/homebrew/bin:/usr/bin:/bin"
export CL_IMP_03_SDK_ROOT="$usb/ClarityLinkStudio/tool-cache/android-sdk"
export CL_IMP_03_BUILD_TOOLS_VERSION=36.1.0
export JAVAC="$JAVA_HOME/bin/javac"
export KEYTOOL="$JAVA_HOME/bin/keytool"
export PYTHON="$usb/ClarityLinkStudio/tool-cache/venvs/cl-t111-tests/bin/python"
export NODE=/opt/homebrew/bin/node

for path in "$TMPDIR" "$JAVA_HOME" "$CL_IMP_03_SDK_ROOT" "$PYTHON" "$NODE"; do
  [[ -e "$path" ]] || { echo "Required USB or configured tool path missing: $path" >&2; exit 3; }
done
[[ "$(cd "$TMPDIR" && pwd -P)" == "$usb"/* ]] || {
  echo 'Temporary directory does not resolve to the USB volume.' >&2; exit 3;
}

adb="$CL_IMP_03_SDK_ROOT/platform-tools/adb"
serial='emulator-5556'
devices=$("$adb" devices | awk 'NR > 1 && $2 == "device" {print $1}')
[[ "$devices" == "$serial" ]] || {
  printf 'Expected only the existing isolated API17 guest %s; found: %s\n' "$serial" "$devices" >&2
  exit 4
}
[[ $("$adb" -s "$serial" shell getprop ro.build.version.sdk | tr -d '\r') == 17 ]] || {
  echo 'The selected guest is not API 17.' >&2; exit 4;
}
[[ $("$adb" -s "$serial" shell getprop ro.product.cpu.abi | tr -d '\r') == armeabi-v7a ]] || {
  echo 'The selected guest is not the expected ARMv7 lab.' >&2; exit 4;
}

run_id=$(date -u +%Y%m%dT%H%M%SZ)
out="$repo/build/cl_t111_texture_host_verify_$run_id"
"$repo/tools/build_cl_t111_texture_host_integration_test_apk.sh" "$out"
apk="$out/claritylink-texture-host-test.apk"
"$adb" -s "$serial" uninstall org.claritylink.textureview.test >/dev/null 2>&1 || true
"$adb" -s "$serial" install "$apk" | tee "$out/install.txt"
"$adb" -s "$serial" shell am instrument -w \
  -e class org.claritylink.android.TextureViewVideoOutputLifecycleTest,org.claritylink.android.SecondaryDisplayHostTextureViewHostTest \
  org.claritylink.textureview.test/android.test.InstrumentationTestRunner \
  | tee "$out/instrumentation.txt"
grep -Fq 'OK (4 tests)' "$out/instrumentation.txt" || {
  echo 'API17 TextureView/Presentation/MediaCodec instrumentation did not pass.' >&2; exit 5;
}

"$repo/tools/run_tests.sh"
echo "CL_T111_END_TO_END_46_VERIFICATION_PASS artifact_dir=$out display_claim=logical-surface-submission-only genuine_media=UNAVAILABLE"
