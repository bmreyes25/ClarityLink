#!/system/bin/sh
# ClarityLink jmcs launcher. install_boot_persistence.sh installs it as
# /system/bin/jmcs and moves the stock binary to /system/bin/jmcs.stock.
# init starts it at boot, so the hook is loaded from jmcs's first moment and
# nothing restarts jmcs mid-boot (a restart after the iPhone has connected
# crashes the factory media stack: docs/STABILITY.md, startup bug).
# Stock jmcs runs instead when /data/local/tmp/cp_disable exists (off switch),
# when /dev/.cl_stock exists (stock until the next boot; restore_stock.sh), or
# when a ClarityLink file is missing.
D=/data/local/tmp
if [ ! -e $D/cp_disable ] && [ ! -e /dev/.cl_stock ] && [ -x $D/jmcs_p2_wrapper.sh ] && [ -x $D/jmcs.real ]; then
    exec $D/jmcs_p2_wrapper.sh
fi
exec /system/bin/jmcs.stock
