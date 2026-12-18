#!/bin/bash
# Resolves build tools and private paths from standard environment variables.
# Source it; do not run it. Used by the build scripts, eval/ and tests/.
#
#   ANDROID_SDK_ROOT (or ANDROID_HOME)  Android SDK with build-tools, platform-tools
#                                       and platforms/android-17
#   ANDROID_NDK_HOME (or ANDROID_NDK_ROOT)  NDK (r23c tested); default: newest under the SDK
#   NDK_CC          explicit clang (overrides the NDK lookup)
#   LLVM_BIN        llvm-readelf/llvm-nm/llvm-strings directory (default: the NDK's)
#   JAVA_HOME       JDK 17
#   CLARITYLINK_PRIVATE_DIR  per-owner files kept OUT of the repository:
#                   module.keystore (APK signing key) and cp_info_*.bin captures.
#                   Default: ~/.claritylink

SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
NDK_ROOT="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"
if [[ -z "$NDK_ROOT" && -n "$SDK_ROOT" && -d "$SDK_ROOT/ndk" ]]; then
    NDK_ROOT="$(find "$SDK_ROOT/ndk" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -n 1)"
fi
# The NDK's armv7a-*-clang wrapper scripts break on paths with spaces, so the
# real clang is called with an explicit --target by the build scripts.
if [[ -z "${NDK_CC:-}" && -n "$NDK_ROOT" ]]; then
    NDK_CC="$(find "$NDK_ROOT/toolchains/llvm/prebuilt" -path '*/bin/clang' 2>/dev/null | head -n 1 || true)"
fi
if [[ -z "${LLVM_BIN:-}" ]]; then
    if [[ -n "${NDK_CC:-}" ]]; then
        LLVM_BIN="$(dirname "$NDK_CC")"
    elif command -v llvm-readelf >/dev/null 2>&1; then
        LLVM_BIN="$(dirname "$(command -v llvm-readelf)")"
    fi
fi
BUILD_TOOLS="${ANDROID_BUILD_TOOLS:-}"
if [[ -z "$BUILD_TOOLS" && -n "$SDK_ROOT" && -d "$SDK_ROOT/build-tools" ]]; then
    BUILD_TOOLS="$(find "$SDK_ROOT/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -n 1)"
fi
PLATFORM_JAR="${ANDROID_PLATFORM_JAR:-${SDK_ROOT:+$SDK_ROOT/platforms/android-17/android.jar}}"
CLARITYLINK_PRIVATE_DIR="${CLARITYLINK_PRIVATE_DIR:-$HOME/.claritylink}"
export NDK_CC LLVM_BIN BUILD_TOOLS PLATFORM_JAR CLARITYLINK_PRIVATE_DIR
