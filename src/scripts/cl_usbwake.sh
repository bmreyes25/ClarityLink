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
# A wireless CarPlay adapter looks like an iPhone on USB but starts up slower, and cutting its
# power starts it over (2026-12-22: cut twice while starting, CarPlay came up only after the
# rescue gave up). So when the last CarPlay session was single-screen, as adapters are, it waits
# SLOW_GRACE_S instead. After any power cut it also waits SLOW_GRACE_S before the next one.
# It also recovers from a jmcs crash while the iPhone is switching to CarPlay (2026-12-24): the
# phone stays in CarPlay mode, bus 3 stays gone, and the new jmcs waits for a phone it cannot see
# ("confirm your phone is connected"). jmcs_wrapper.sh leaves $RESTARTED when jmcs starts again;
# if no CarPlay connection follows within the same grace time, the port is power-cycled once. Done
# by hand on the car that day: CarPlay was back on both screens about 10 s after the power returned.
# The CL_* overrides exist for tests/check_usbwake.sh only.
D=${CL_DIR:-/data/local/tmp}
BB=${CL_BB:-/system/xbin/busybox}
SYS=${CL_SYS:-/sys}
LOCK=${CL_USBWAKE_LOCK:-/dev/.cl_usbwake}   # tmpfs: one instance per boot
RESTARTED=${CL_JMCS_RESTARTED:-/dev/.cl_jmcs_restarted}
POLL_S=${CL_POLL_S:-3}
GRACE_S=${CL_GRACE_S:-15}
SLOW_GRACE_S=${CL_SLOW_GRACE_S:-60}   # adapter used last; it needed about 31 s after a power cut
HOOK_LOG=$D/cp_p2.log
PM=$SYS/devices/platform/melco_pm
USB=$SYS/bus/usb/devices
LOG=$D/cl_boot/usbwake.log
LOG_MAX_BYTES=16384
OFF_S=${CL_OFF_S:-2}
MAX_TRIES=2                  # per wake
MAX_PER_WINDOW=6             # in all, so nothing can turn into a power-cut loop
WINDOW_S=3600                # not per boot: the unit sleeps for days without rebooting
CONFIRM_S=${CL_CONFIRM_S:-3}  # "no phone" must hold this many seconds in a row
REQ=claritylink
SAVER_DELAY_S=90             # lets the wake settle first, as at boot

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

uptime_s() { up="$($BB cut -d' ' -f1 /proc/uptime)"; echo "${up%%.*}"; }   # includes time asleep

# The hook logs "accept" for each CarPlay connection and "OVERRODE SETUP1" once it is two-screen.
last_was_single_screen() {
    case "$($BB grep -E 'accept port=|OVERRODE SETUP1 ' "$HOOK_LOG" 2>/dev/null | $BB tail -n 1)" in
        *"accept port="*) return 0 ;;
    esac
    return 1
}

# The hook logs "loaded" at each jmcs start, so an "accept" after the last one is a new connection.
connected_since_start() {
    case "$($BB grep -E 'accept port=|loaded pid=' "$HOOK_LOG" 2>/dev/null | $BB tail -n 1)" in
        *"accept port="*) return 0 ;;
    esac
    return 1
}

set_grace() {
    grace=$GRACE_S
    last_was_single_screen && grace=$SLOW_GRACE_S
}

# Counts one power-cycle. Fails when the limit for this window is used up.
take_cycle() {
    now_s="$(uptime_s)"
    if [ $((now_s - window_start)) -ge $WINDOW_S ]; then
        window_start=$now_s
        cycles=0
    fi
    if [ $cycles -ge $MAX_PER_WINDOW ]; then
        log "$1; power-cycle limit $MAX_PER_WINDOW per ${WINDOW_S}s reached, leaving it"
        return 1
    fi
    cycles=$((cycles + 1))
}

# Waits up to $grace seconds for the phone. 0: phone or CarPlay there; 1: still missing; 2: car went off.
wait_for_phone() {
    t=0
    while [ $t -lt "$grace" ]; do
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
    set_grace
    wait_for_phone
    [ $? -eq 1 ] || return
    try=1
    while [ $try -le $MAX_TRIES ]; do
        take_cycle "no iPhone after wake" || return
        log "car on, no iPhone on the port after ${grace}s; power-cycling it ($try/$MAX_TRIES)"
        power_cycle_port || return
        # The power cut also restarts an adapter; do not cut again while it starts up.
        grace=$SLOW_GRACE_S
        wait_for_phone
        case $? in
            0) log "iPhone back after port power-cycle $try"; return ;;
            2) return ;;
        esac
        try=$((try + 1))
    done
    log "no iPhone after $MAX_TRIES power-cycles (none plugged in, or a cable fault); leaving it"
}

check_after_restart() {
    rm -f "$RESTARTED"
    set_grace
    t=0
    while [ $t -lt "$grace" ]; do
        car_on || return
        carplay_on || return        # back in host mode: the new jmcs can find the phone itself
        connected_since_start && return
        sleep 1
        t=$((t + 1))
    done
    take_cycle "jmcs restarted, phone stuck in CarPlay mode" || return
    log "jmcs restarted, phone stuck in CarPlay mode after ${grace}s; power-cycling it (1/1)"
    power_cycle_port
}

# A request left by a run that was killed mid-cut (SIGKILL cannot be trapped) would keep the
# port off; dropping a name the driver does not hold is a harmless EINVAL.
drop_request
cycles=0
window_start="$(uptime_s)"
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
            # The factory navigation app is back after every car-off; stop it again if the saver is on.
            [ -x $D/cl_conserve.sh ] && $D/cl_conserve.sh $SAVER_DELAY_S wake </dev/null >/dev/null 2>&1 &
            check_after_wake
        fi
        [ -e "$RESTARTED" ] && check_after_restart
    else
        was_on=0
        rm -f "$RESTARTED"
    fi
    sleep "$POLL_S"
done
