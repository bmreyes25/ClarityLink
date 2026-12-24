#!/bin/bash
# Builds build/libcp_p2.so for the Clarity (ARMv7, Android API 17 bionic).
set -euo pipefail
cd "$(dirname "$0")"
source ../scripts/toolchain.sh
mkdir -p build
[[ -x "${NDK_CC:-}" ]] || { echo "Error: NDK clang not found; set ANDROID_NDK_HOME (r23c tested) or NDK_CC" >&2; exit 1; }

# NDK r23 has no API 17 sysroot; API 21 headers are used but only symbols that
# exist in the Clarity's API 17 libc/libdl are referenced (checked by
# tests/check_native_imports.sh). sysv hash: the API 17 linker has no GNU hash.
"$NDK_CC" --target=armv7a-linux-androideabi21 -mthumb -shared -fPIC -O2 -Wall -Wextra -Werror \
    -Wl,--hash-style=sysv -Wl,-z,noexecstack \
    -o build/libcp_p2.so hook.c iap2_fix.c -ldl

ls -lh build/libcp_p2.so
