#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build

if [[ -z "${CLARITY_JMCS:-}" || -z "${CLARITY_JMCS_SHA256:-}" ]]; then
    echo "Set CLARITY_JMCS and CLARITY_JMCS_SHA256 from the private Clarity archive index." >&2
    exit 2
fi

python3 ../scripts/gen_clarity_offsets.py \
    --jmcs "$CLARITY_JMCS" \
    --expected-sha256 "$CLARITY_JMCS_SHA256" \
    --nm "${NM:-nm}" \
    --output build/clarity_offsets.h \
    --profile-output build/cl_t111_jmcs.profile

if [[ -z "${NDK_CC:-}" ]]; then
    NDK_CC="$(find /opt/homebrew/Caskroom/android-ndk "$HOME/Library/Android/sdk/ndk" /usr/local/share/android-ndk -name 'armv7a-linux-androideabi21-clang' 2>/dev/null | head -n 1 || true)"
fi

if [[ -z "${NDK_CC:-}" || ! -x "$NDK_CC" ]]; then
    echo "Error: set NDK_CC to your armv7a-linux-androideabi21-clang (or api17+) binary." >&2
    exit 1
fi

"$NDK_CC" -shared -fPIC -O2 -Wall -Wextra -I build \
    -Wl,--hash-style=sysv \
    -o build/libcl_t111.so hook.c -ldl

ls -lh build/libcl_t111.so
