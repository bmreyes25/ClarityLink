#!/bin/bash
# Builds eval/build/fixture_server (ARMv7, Android API 17 libc) and a host copy
# of its clip parser (eval/build/fixture_parse_host) for offline tests.
set -euo pipefail
cd "$(dirname "$0")"
source ../src/scripts/toolchain.sh
mkdir -p build
[[ -x "${NDK_CC:-}" ]] || { echo "Error: NDK clang not found; set ANDROID_NDK_HOME or NDK_CC" >&2; exit 1; }

"$NDK_CC" --target=armv7a-linux-androideabi21 -mthumb -fPIE -pie -O2 -Wall -Wextra -Werror \
    -Wl,--hash-style=sysv -o build/fixture_server fixture_server.c
cc -O2 -Wall -Wextra -Werror -DFIXTURE_HOST_TEST -o build/fixture_parse_host fixture_server.c
ls -lh build/fixture_server build/fixture_parse_host
