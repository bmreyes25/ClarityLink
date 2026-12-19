#!/bin/bash
# Checks install_boot_persistence.sh's install-recovery2.sh transform against
# the archived Clarity file: it removes the legacy ClarityLink boot block so the
# result is the original byte for byte, leaves a clean file unchanged, is
# idempotent, and the result is valid sh. Also syntax-checks jmcs_launcher.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
source src/scripts/toolchain.sh
sh -n src/scripts/jmcs_launcher.sh
head -1 src/scripts/jmcs_launcher.sh | grep -qx '#!/system/bin/sh' || { echo "FAIL: launcher shebang"; exit 1; }
CLARITYLINK_SYSTEM_TAR_PATH="${CLARITYLINK_SYSTEM_TAR:-}"
if [[ -z "$CLARITYLINK_SYSTEM_TAR_PATH" || ! -f "$CLARITYLINK_SYSTEM_TAR_PATH" ]]; then
    echo "SKIP: set CLARITYLINK_SYSTEM_TAR to your head unit's archived system.tar to run this check"; exit 0
fi
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
tar -xOf "$CLARITYLINK_SYSTEM_TAR_PATH" system/etc/install-recovery2.sh > "$work/orig.sh"
sed -n "/<<'PY'$/,/^PY$/p" src/scripts/install_boot_persistence.sh | sed '1d;$d' > "$work/transform.py"
# The legacy block exactly as earlier installers inserted it (after the shebang).
python3 -I - "$work/orig.sh" "$work/legacy.sh" <<'PY'
import sys
orig = open(sys.argv[1]).read()
block = """
# ClarityLink persistent jmcs hook
if [ ! -e /data/local/tmp/cp_disable ] && [ -x /data/local/tmp/jmcs_p2_wrapper.sh ] && [ -x /data/local/tmp/jmcs.real ]; then
    if [ -z "$(/system/xbin/busybox pidof jmcs.real 2>/dev/null)" ]; then
        /system/xbin/busybox mount --bind /data/local/tmp/jmcs_p2_wrapper.sh /system/bin/jmcs
        /system/xbin/busybox killall jmcs 2>/dev/null
    fi
fi
# end ClarityLink
"""
first, rest = orig.split("\n", 1)
open(sys.argv[2], "w", newline="\n").write(first + "\n" + block + rest)
PY
python3 -I "$work/transform.py" "$work/legacy.sh" "$work/clean.sh"
python3 -I "$work/transform.py" "$work/clean.sh" "$work/again.sh"
python3 -I "$work/transform.py" "$work/orig.sh" "$work/untouched.sh"
cmp -s "$work/clean.sh" "$work/orig.sh" || { echo "FAIL: legacy block not removed cleanly"; exit 1; }
cmp -s "$work/again.sh" "$work/orig.sh" || { echo "FAIL: not idempotent"; exit 1; }
cmp -s "$work/untouched.sh" "$work/orig.sh" || { echo "FAIL: clean file changed"; exit 1; }
sh -n "$work/clean.sh"
echo "PASS: launcher is valid sh; legacy boot block removed to the original byte for byte; idempotent"
