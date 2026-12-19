#!/bin/bash
# Optional: re-applies the jmcs bind mount at every boot.
#
# Clarity difference: /system/etc/install-recovery2.sh is Honda Hack's USB
# recovery loop (it runs recovery.sh from /mnt/usbdrive1|2 for ~5 minutes after
# boot). That loop is the way back if anything goes wrong, so this script only
# inserts a short block after the shebang and verifies the original loop is
# still present, byte for byte, after the edit. The block is skipped when
# /data/local/tmp/cp_disable exists (recovery/recovery.sh creates it).
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_preflight

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
backup="install-recovery2.sh.backup-$(date +%Y%m%d-%H%M%S)"
"$ADB" -s "$HU" pull /system/etc/install-recovery2.sh "$work/orig.sh"
cp "$work/orig.sh" "$backup"

python3 -I - "$work/orig.sh" "$work/new.sh" <<'PY'
import sys
src, dst = sys.argv[1], sys.argv[2]
orig = open(src).read()
MARKER = "# ClarityLink persistent jmcs hook"
if MARKER in orig:
    print("already installed"); open(dst, "w").write(orig); sys.exit(0)
for needle in ("/mnt/usbdrive1/recovery.sh", "/data/local/tmp/recovery.sh"):
    if needle not in orig:
        sys.exit(f"refusing: install-recovery2.sh lacks the Honda Hack USB recovery loop ({needle})")
if not orig.startswith("#!/system/bin/sh"):
    sys.exit("refusing: unexpected shebang")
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
new = first + "\n" + block + rest
assert new.endswith(rest) and rest in new, "original loop must be preserved"
open(dst, "w", newline="\n").write(new)
PY

"$ADB" -s "$HU" push "$work/new.sh" /data/local/tmp/install-recovery2.sh.new
# Rename into place (new inode): Honda Hack's loop may be executing the old file right now.
hu_su "[ -f /data/local/tmp/install-recovery2.sh.orig ] || cp /system/etc/install-recovery2.sh /data/local/tmp/install-recovery2.sh.orig
mount -o remount,rw /system
cp /data/local/tmp/install-recovery2.sh.new /system/etc/install-recovery2.sh.tmp
chmod 755 /system/etc/install-recovery2.sh.tmp
chown root:shell /system/etc/install-recovery2.sh.tmp
mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
mount -o remount,ro /system
rm -f /data/local/tmp/install-recovery2.sh.new"

want="$(shasum -a 256 "$work/new.sh" | awk '{print $1}')"
got="$(hu_su "$BB sha256sum /system/etc/install-recovery2.sh" | awk '{print $1}')"
if [[ "$got" != "$want" ]]; then
    echo "Error: installed file hash $got != $want; restoring the original" >&2
    hu_su "mount -o remount,rw /system
cp /data/local/tmp/install-recovery2.sh.orig /system/etc/install-recovery2.sh.tmp
chmod 755 /system/etc/install-recovery2.sh.tmp
chown root:shell /system/etc/install-recovery2.sh.tmp
mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
mount -o remount,ro /system"
    exit 1
fi
echo "Verified on unit: sha256 $got" "Installed. Local backup: $backup  On-unit backup: /data/local/tmp/install-recovery2.sh.orig"
echo "Undo: HU_ADDR=$HU src/scripts/restore_stock.sh --remove-persistence"
