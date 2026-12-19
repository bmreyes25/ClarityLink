#!/bin/bash
# Makes the hook permanent: installs jmcs_launcher.sh as /system/bin/jmcs and
# keeps the stock binary as /system/bin/jmcs.stock. init then starts jmcs with
# the hook from the first moment of every boot, so nothing restarts it later.
#
# Earlier versions bind-mounted the wrapper from Honda Hack's
# /system/etc/install-recovery2.sh and killed the running jmcs 45-60 s into
# boot. With the iPhone already connected, that kill crashed the factory media
# stack and left CarPlay at "no device connected" (startup bug,
# docs/STABILITY.md). This script removes that block if present. Honda Hack's
# USB recovery loop stays byte for byte; tests/check_persistence.sh checks it.
#
# Takes effect at the next real restart (car off and locked ~10 min, or hold
# audio power until "restart"). Never 'adb reboot'. Undo:
#   HU_ADDR=<ip>:5555 src/scripts/restore_stock.sh --remove-persistence
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_preflight
D=/data/local/tmp

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

has_files="$(hu_su "[ -x $D/jmcs_p2_wrapper.sh ] && [ -x $D/jmcs.real ] && [ -f $D/libcp_p2.so ] && echo yes")"
if [[ "$has_files" != "yes" ]]; then
    echo "Error: run src/scripts/deploy.sh first (wrapper, jmcs.real or hook missing on the unit)." >&2
    exit 1
fi

echo "[1/2] Installing the jmcs launcher..."
"$ADB" -s "$HU" push jmcs_launcher.sh "$D/jmcs_launcher.sh.new" >/dev/null
# The old bind mount (if any) hides /system/bin/jmcs; drop it first. The running
# jmcs keeps its own file open, so nothing restarts now.
hu_su "$BB umount /system/bin/jmcs 2>/dev/null; true" >/dev/null
if [[ "$(hu_su "[ -f /system/bin/jmcs.stock ] && echo yes")" != "yes" ]]; then
    sys_sum="$(hu_su "$BB sha256sum /system/bin/jmcs" | awk '{print $1}')"
    if [[ "$sys_sum" != "$CLARITY_JMCS_SHA256" ]]; then
        echo "Error: /system/bin/jmcs is not the stock binary (${sys_sum:-unreadable}); nothing changed." >&2
        exit 1
    fi
    # Copy (not move): /system/bin/jmcs must exist at every moment, or init has nothing to
    # start if the link drops or the unit restarts mid-install. The launcher replaces it
    # below by an atomic rename. 13 MB on /system, which has ~280 MB free.
    hu_su "mount -o remount,rw /system && $BB cp /system/bin/jmcs /system/bin/jmcs.stock.tmp && chmod 755 /system/bin/jmcs.stock.tmp && mv /system/bin/jmcs.stock.tmp /system/bin/jmcs.stock; mount -o remount,ro /system" >/dev/null
fi
stock_sum="$(hu_su "$BB sha256sum /system/bin/jmcs.stock" | awk '{print $1}')"
if [[ "$stock_sum" != "$CLARITY_JMCS_SHA256" ]]; then
    echo "Error: /system/bin/jmcs.stock is not the stock binary (${stock_sum:-missing}). Stopping." >&2
    exit 1
fi
hu_su "mount -o remount,rw /system
cp $D/jmcs_launcher.sh.new /system/bin/jmcs.tmp
chmod 755 /system/bin/jmcs.tmp
chown root:shell /system/bin/jmcs.tmp
mv /system/bin/jmcs.tmp /system/bin/jmcs
mount -o remount,ro /system
rm -f $D/jmcs_launcher.sh.new" >/dev/null
want="$(shasum -a 256 jmcs_launcher.sh | awk '{print $1}')"
got="$(hu_su "$BB sha256sum /system/bin/jmcs" | awk '{print $1}')"
if [[ "$got" != "$want" ]]; then
    echo "Error: launcher hash $got != $want; putting stock jmcs back" >&2
    hu_su "mount -o remount,rw /system && cp /system/bin/jmcs.stock /system/bin/jmcs.tmp && chmod 755 /system/bin/jmcs.tmp && mv /system/bin/jmcs.tmp /system/bin/jmcs; mount -o remount,ro /system"
    back="$(hu_su "$BB sha256sum /system/bin/jmcs" | awk '{print $1}')"
    [[ "$back" == "$CLARITY_JMCS_SHA256" ]] && echo "  stock jmcs restored" >&2 \
        || echo "  WARNING: /system/bin/jmcs is not stock ($back); fix before restarting the unit" >&2
    exit 1
fi
echo "  - /system/bin/jmcs is the launcher; stock binary verified at /system/bin/jmcs.stock"

echo "[2/2] Removing the old boot block from install-recovery2.sh (if present)..."
"$ADB" -s "$HU" pull /system/etc/install-recovery2.sh "$work/cur.sh" >/dev/null
python3 -I - "$work/cur.sh" "$work/new.sh" <<'PY'
import sys
src, dst = sys.argv[1], sys.argv[2]
text = open(src).read()
for needle in ("/mnt/usbdrive1/recovery.sh", "/data/local/tmp/recovery.sh"):
    if needle not in text:
        sys.exit(f"refusing: install-recovery2.sh lacks the Honda Hack USB recovery loop ({needle})")
START = "\n# ClarityLink persistent jmcs hook\n"
END = "# end ClarityLink\n"
i = text.find(START)
if i != -1:
    j = text.find(END, i)
    if j == -1:
        sys.exit("refusing: ClarityLink block has no end marker")
    text = text[:i] + text[j + len(END):]
open(dst, "w", newline="\n").write(text)
PY
if cmp -s "$work/cur.sh" "$work/new.sh"; then
    echo "  - no old block; file unchanged"
else
    mkdir -p "$CLARITYLINK_PRIVATE_DIR"
    cp "$work/cur.sh" "$CLARITYLINK_PRIVATE_DIR/install-recovery2.sh.backup-$(date +%Y%m%d-%H%M%S)"
    "$ADB" -s "$HU" push "$work/new.sh" "$D/install-recovery2.sh.new" >/dev/null
    # Rename into place (new inode): Honda Hack's loop may be running the old file.
    hu_su "mount -o remount,rw /system
cp $D/install-recovery2.sh.new /system/etc/install-recovery2.sh.tmp
chmod 755 /system/etc/install-recovery2.sh.tmp
chown root:shell /system/etc/install-recovery2.sh.tmp
mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
mount -o remount,ro /system
rm -f $D/install-recovery2.sh.new" >/dev/null
    want="$(shasum -a 256 "$work/new.sh" | awk '{print $1}')"
    got="$(hu_su "$BB sha256sum /system/etc/install-recovery2.sh" | awk '{print $1}')"
    [[ "$got" == "$want" ]] || { echo "Error: install-recovery2.sh hash $got != $want" >&2; exit 1; }
    echo "  - old block removed (sha256 $got)"
fi
echo "Installed. Takes effect at the next real restart (never 'adb reboot')."
echo "Undo: HU_ADDR=$HU src/scripts/restore_stock.sh --remove-persistence"
