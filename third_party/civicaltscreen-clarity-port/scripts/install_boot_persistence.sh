#!/bin/bash
set -euo pipefail
if [[ "${CLARITY_T111_DEPLOY_APPROVED:-}" != "YES" ||
      "${CLARITY_T111_BOOT_PERSISTENCE_APPROVED:-}" != "YES" ]]; then
    echo "Blocked: persistent boot modification needs separate exact approval; offline feasibility only." >&2
    exit 2
fi
HU="${CLARITY_HU_ADDR:?Set the exact previously authorized Clarity ADB endpoint.}"

adb connect "$HU" >/dev/null 2>&1 || true

# Pull existing /system/etc/install-recovery2.sh as backup
adb -s "$HU" pull /system/etc/install-recovery2.sh install-recovery2.sh.backup

tmp="$(mktemp)"
trap 'rm -f "$tmp"' EXIT

python3 - install-recovery2.sh.backup "$tmp" << 'EOF'
import sys
src, dst = sys.argv[1], sys.argv[2]
with open(src, "r") as f:
    orig = f.read()

marker = "# Clarity Type111 experimental jmcs hook"
if marker in orig:
    print("Boot persistence already installed in install-recovery2.sh")
    with open(dst, "w", newline="\n") as f:
        f.write(orig)
    sys.exit(0)

block = """# Clarity Type111 experimental jmcs hook
if [ -x /data/local/tmp/jmcs_clarity_wrapper.sh ] && [ -x /data/local/tmp/jmcs.real ]; then
    if [ -z "$(busybox pidof jmcs.real 2>/dev/null)" ]; then
        mount -o bind /data/local/tmp/jmcs_clarity_wrapper.sh /system/bin/jmcs
        busybox killall jmcs 2>/dev/null
    fi
fi
"""
lines = orig.splitlines(True)
out = lines[0] + "\n" + block + "".join(lines[1:])
with open(dst, "w", newline="\n") as f:
    f.write(out)
EOF

adb -s "$HU" push "$tmp" /data/local/tmp/install-recovery2.sh.new
adb -s "$HU" shell "su -c '
cp /system/etc/install-recovery2.sh /data/local/tmp/install-recovery2.sh.bak
mount -o remount,rw /system
cp /data/local/tmp/install-recovery2.sh.new /system/etc/install-recovery2.sh
chmod 755 /system/etc/install-recovery2.sh
chown root:shell /system/etc/install-recovery2.sh
mount -o remount,ro /system
rm -f /data/local/tmp/install-recovery2.sh.new
'"
echo "Installed persistent jmcs boot hook into /system/etc/install-recovery2.sh (backup: install-recovery2.sh.backup)"
