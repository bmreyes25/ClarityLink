#!/system/bin/sh
# ClarityLink USB recovery. Copy this file to the root of a USB stick as
# recovery.sh and plug it in. Honda Hack's install-recovery2.sh runs it as root
# within ~1-5 minutes of boot. It disables and removes ClarityLink and
# returns jmcs to stock. Remove the stick afterwards (it runs on every boot).
BB=/system/xbin/busybox
LOG=/data/local/tmp/clarityaltscreen-recovery.log
echo "recovery $(date)" >> $LOG
touch /data/local/tmp/cp_disable
setprop ctl.stop jmcs
sleep 2
$BB umount /system/bin/jmcs >> $LOG 2>&1
if [ -f /data/local/tmp/install-recovery2.sh.orig ]; then
    mount -o remount,rw /system
    # New inode via rename: this file is run from inside that script's loop,
    # and the running shell must keep reading its original copy.
    cp /data/local/tmp/install-recovery2.sh.orig /system/etc/install-recovery2.sh.tmp
    chmod 755 /system/etc/install-recovery2.sh.tmp
    chown root:shell /system/etc/install-recovery2.sh.tmp
    mv /system/etc/install-recovery2.sh.tmp /system/etc/install-recovery2.sh
    mount -o remount,ro /system
    echo "restored install-recovery2.sh" >> $LOG
fi
rm -f /data/local/tmp/jmcs_p2_wrapper.sh /data/local/tmp/libcp_p2.so
setprop ctl.start jmcs
# pm needs a running system_server. If it fails (e.g. the framework is not up),
# delete the APK so Honda Hack's XposedBridge has nothing to load at next boot
# (it loads /data/app/cn.autohack.coolui-{1,2}.apk by path). PackageManager
# drops the missing package on its next scan.
if pm uninstall cn.autohack.coolui >> $LOG 2>&1; then
    echo "module uninstalled via pm" >> $LOG
else
    rm -f /data/app/cn.autohack.coolui-1.apk /data/app/cn.autohack.coolui-2.apk
    echo "pm unavailable; removed coolui APK files directly" >> $LOG
fi
# Session captures written by the hook.
rm -f /data/local/tmp/cp_p2.log /data/local/tmp/cp_info_orig.bin /data/local/tmp/jmcs_p2.log
echo "done; reboot to unload the Xposed module from memory" >> $LOG
