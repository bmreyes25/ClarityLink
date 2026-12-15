#!/system/bin/sh
STOCK=/data/local/tmp/jmcs.real
PROFILE=/data/local/tmp/cl_t111_jmcs.profile
LIB=/data/local/tmp/libcl_t111.so
LOG=/data/local/tmp/cl_t111.log
if [ ! -x "$STOCK" ] || [ ! -r "$PROFILE" ] || [ ! -r "$LIB" ]; then
    echo "Clarity Type111 profile incomplete; starting the preserved stock copy" >> "$LOG"
    exec "$STOCK"
fi
EXPECTED=$(/system/xbin/busybox sed -n 's/^expected_sha256=//p' "$PROFILE")
ACTUAL=$(/system/xbin/busybox sha256sum "$STOCK" | /system/xbin/busybox awk '{print $1}')
if [ -z "$EXPECTED" ] || [ "$ACTUAL" != "$EXPECTED" ]; then
    echo "Clarity Type111 firmware digest mismatch; starting stock JMCS" >> "$LOG"
    exec "$STOCK"
fi
export LD_PRELOAD="$LIB"
exec "$STOCK" >> "$LOG" 2>&1
