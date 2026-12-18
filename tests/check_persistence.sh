#!/bin/bash
# Applies install_boot_persistence.sh's edit to the archived Clarity
# install-recovery2.sh and checks: valid sh syntax, Honda Hack USB recovery
# loop preserved byte for byte, idempotent on a second run.
set -euo pipefail
cd "$(dirname "$0")/.."
source src/scripts/toolchain.sh
CLARITYLINK_SYSTEM_TAR_PATH="${CLARITYLINK_SYSTEM_TAR:-}"
if [[ -z "$CLARITYLINK_SYSTEM_TAR_PATH" || ! -f "$CLARITYLINK_SYSTEM_TAR_PATH" ]]; then
    echo "SKIP: set CLARITYLINK_SYSTEM_TAR to your head unit's archived system.tar to run this check"; exit 0
fi
TAR="$CLARITYLINK_SYSTEM_TAR_PATH"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT
tar -xOf "$TAR" system/etc/install-recovery2.sh > "$work/orig.sh"
sed -n "/<<'PY'$/,/^PY$/p" src/scripts/install_boot_persistence.sh | sed '1d;$d' > "$work/transform.py"
python3 -I "$work/transform.py" "$work/orig.sh" "$work/new.sh"
python3 -I "$work/transform.py" "$work/new.sh" "$work/again.sh" >/dev/null
sh -n "$work/new.sh"
tail -n +2 "$work/orig.sh" > "$work/loop"
python3 -I -c 'import sys; n=open(sys.argv[1]).read(); l=open(sys.argv[2]).read(); assert n.endswith(l), "loop altered"' "$work/new.sh" "$work/loop"
cmp -s "$work/new.sh" "$work/again.sh" || { echo "FAIL: not idempotent"; exit 1; }
echo "PASS: persistence edit is valid sh, keeps the USB recovery loop intact, idempotent"
