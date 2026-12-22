#!/system/bin/sh
# USB wake rescue. Started once per boot, in its own session, by jmcs_wrapper.sh.
# After a long sleep (30 min, overnight) the head unit sometimes powers the iPhone port back up
# and never sees the phone again; CarPlay then waits forever until the unit is restarted
# (2026-12-21: two wakes in a row, no iPhone on USB bus 3 after either; a 2-minute and a
# 26-minute sleep the same day came back in about 3 s).
# Cutting the iPhone port's power for 2 s brings the phone back in under 4 s (tested on the car
# 2026-12-21, CarPlay returned on both screens). This does that, only when it is needed:
#   car on    = the factory's USB host 1 is registered (PowerManagerApService powers it off at
#               car-off and back on at wake, before anything else)
#   CarPlay   = USB bus 3 is gone: the port has switched to device mode, the iPhone is host
#   no phone  = bus 3 is up as host but nothing is attached to it
# When the car comes on after a sleep and after GRACE_S there is neither a phone nor CarPlay, the port is
# power-cycled through the factory power driver (melco_pm). Requests there are counted by name,
# so ours ("claritylink") never cancels the factory's own. With no phone plugged in this costs
# one harmless 2-second power cut per wake (twice at most).
# The CL_* overrides exist for tests/check_usbwake.sh only.
D=${CL_DIR:-/data/local/tmp}
BB=${CL_BB:-/system/xbin/busybox}
SYS=${CL_SYS:-/sys}
LOCK=${CL_USBWAKE_LOCK:-/dev/.cl_usbwake}   # tmpfs: one instance per boot
POLL_S=${CL_POLL_S:-3}
GRACE_S=${CL_GRACE_S:-15}
PM=$SYS/devices/platform/melco_pm
USB=$SYS/bus/usb/devices
LOG=$D/cl_boot/usbwake.log
LOG_MAX_BYTES=16384
OFF_S=${CL_OFF_S:-2}
MAX_TRIES=2                  # per wake
MAX_PER_BOOT=6               # in all, so nothing can turn into a power-cut loop
CONFIRM_S=${CL_CONFIRM_S:-3}  # "no phone" must hold this many seconds in a row
REQ=claritylink

mkdir "$LOCK" 2>/dev/null || exit 0
mkdir -p $D/cl_boot
log() {
    if [ "$($BB stat -c %s "$LOG" 2>/dev/null || echo 0)" -gt $LOG_MAX_BYTES ]; then
        $BB tail -n 100 "$LOG" > "$LOG.tmp" && mv -f "$LOG.tmp" "$LOG"
    fi
    echo "$($BB date +%s) up $($BB cut -d' ' -f1 /proc/uptime) $*" >> "$LOG"
}
car_on() { [ -e "$USB/usb1" ]; }
carplay_on() { [ ! -e "$USB/usb3" ]; }
phone_on_port() { [ -e "$USB/3-1" ]; }
phone_ok() { carplay_on || phone_on_port; }

# Waits up to GRACE_S for the phone. 0: phone or CarPlay there; 1: still missing; 2: car went off.
wait_for_phone() {
    t=0
    while [ $t -lt "$GRACE_S" ]; do
        car_on || return 2
        phone_ok && return 0
        sleep 1
        t=$((t + 1))
    done
    # A single sample can land inside the iPhone's host/device role swap; require it to hold.
    t=0
    while [ $t -lt $CONFIRM_S ]; do
        phone_ok && return 0
        car_on || return 2
        sleep 1
        t=$((t + 1))
    done
    return 1
}

drop_request() { echo $REQ > "$PM/usb1_vbus_off_drop" 2>/dev/null; }

power_cycle_port() {
    # Power must come back even if this script is stopped mid-cut or one write fails, or the
    # port stays dead until a restart.
    trap 'drop_request; exit 1' TERM INT HUP
    echo $REQ > "$PM/usb1_vbus_off_req" || { trap - TERM INT HUP; log "port power-off request failed"; return 1; }
    sleep "$OFF_S"
    for _ in 1 2 3; do
        if drop_request; then trap - TERM INT HUP; return 0; fi
        sleep 1
    done
    trap - TERM INT HUP
    log "port power-on request failed three times"
    return 1
}

check_after_wake() {
    wait_for_phone
    [ $? -eq 1 ] || return
    try=1
    while [ $try -le $MAX_TRIES ]; do
        if [ $cycles -ge $MAX_PER_BOOT ]; then
            log "no iPhone after wake; power-cycle limit $MAX_PER_BOOT reached this boot, leaving it"
            return
        fi
        cycles=$((cycles + 1))
        log "car on, no iPhone on the port after ${GRACE_S}s; power-cycling it ($try/$MAX_TRIES)"
        power_cycle_port || return
        wait_for_phone
        case $? in
            0) log "iPhone back after port power-cycle $try"; return ;;
            2) return ;;
        esac
        try=$((try + 1))
    done
    log "no iPhone after $MAX_TRIES power-cycles (none plugged in, or a cable fault); leaving it"
}

# A request left by a run that was killed mid-cut (SIGKILL cannot be trapped) would keep the
# port off; dropping a name the driver does not hold is a harmless EINVAL.
drop_request
cycles=0
# Cold boots are left alone: the failure is seen only on wakes from sleep, and early boot is
# when the factory camera hands the screen over (no USB power cuts during that).
was_on=0
car_on && was_on=1
log "armed (car $( [ $was_on -eq 1 ] && echo on || echo off ))"
while :; do
    [ -e $D/cp_disable ] && exit 0
    if car_on; then
        if [ $was_on -eq 0 ]; then
            was_on=1
            check_after_wake
        fi
    else
        was_on=0
    fi
    sleep "$POLL_S"
done
