#!/bin/bash
# Verifies every undefined symbol in build/libcp_p2.so is exported by the
# Clarity firmware's own libc.so / libdl.so / libm.so (API 17), and that the
# library needs nothing else. Reads the archived system.tar; writes nothing
# outside a temporary directory.
set -euo pipefail
cd "$(dirname "$0")/.."
source src/scripts/toolchain.sh
CLARITYLINK_SYSTEM_TAR_PATH="${CLARITYLINK_SYSTEM_TAR:-}"
if [[ -z "$CLARITYLINK_SYSTEM_TAR_PATH" || ! -f "$CLARITYLINK_SYSTEM_TAR_PATH" ]]; then
    echo "SKIP: set CLARITYLINK_SYSTEM_TAR to your head unit's archived system.tar to run this check"; exit 0
fi
TAR="$CLARITYLINK_SYSTEM_TAR_PATH"
LLVM="$LLVM_BIN"
LIB="${1:-src/native/build/libcp_p2.so}"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

tar -xf "$TAR" -C "$work" system/lib/libc.so system/lib/libdl.so system/lib/libm.so
for l in libc libdl libm; do
    "$LLVM/llvm-nm" -D --defined-only "$work/system/lib/$l.so" | awk '{print $NF}'
done | sort -u > "$work/exports"

needed="$("$LLVM/llvm-readelf" -d "$LIB" | awk '/NEEDED/{gsub(/[\[\]]/,"",$NF); print $NF}' | sort | tr '\n' ' ')"
echo "NEEDED: $needed"
for n in $needed; do
    case "$n" in libc.so|libdl.so|libm.so) ;; *) echo "FAIL: unexpected dependency $n"; exit 1;; esac
done

"$LLVM/llvm-nm" -D --undefined-only "$LIB" | awk '{print $NF}' | sed 's/@.*//' | sort -u > "$work/imports"
missing="$(comm -23 "$work/imports" "$work/exports")"
if [[ -n "$missing" ]]; then
    echo "FAIL: symbols missing from Clarity API 17 libraries:"; echo "$missing"; exit 1
fi
if "$LLVM/llvm-readelf" -S "$LIB" | grep -q '\.gnu\.hash'; then
    echo "FAIL: .gnu.hash present (API 17 linker needs sysv hash)"; exit 1
fi
echo "PASS: $(wc -l < "$work/imports" | tr -d ' ') imports all resolve in Clarity libc/libdl/libm"
