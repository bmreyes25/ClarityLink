#!/system/bin/sh
# CarPlay recovery watchdog. Started in its own session by jmcs_wrapper.sh for each jmcs start,
# with that jmcs's pid. jmcs talks to the factory media service (mcservice). When mcservice dies
# and Android starts a new one, jmcs sometimes stays attached to the dead one: the phone then
# never gets a CarPlay session ("CarPlay err") until jmcs restarts (2026-12-19: mcservice died
# three times at boot, and again at a car-off; restarting jmcs by hand brought CarPlay back).
# This waits until mcservice has a new pid that stays the same for SETTLE_S, then ends jmcs so
# init starts it again. A new jmcs starts a new watchdog, so this one then exits.
# Tradeoff: jmcs gives no signal that it is attached to a dead mcservice, so any lasting mcservice
# change restarts it, even in the rare case jmcs had reattached; the phone then reconnects in a
# few seconds. MAX_RESTARTS bounds this per boot.
#   cl_watchdog.sh <jmcs-pid>
# The CL_* overrides exist for tests/check_watchdog.sh only.
D=${CL_DIR:-/data/local/tmp}
BB=${CL_BB:-/system/xbin/busybox}
MCS=com.mitsubishielectric.ada.framework.mcservice
LOG=$D/cl_boot/watchdog.log
COUNT=${CL_WD_COUNT:-/dev/.cl_wd_restarts}   # tmpfs: resets every boot
POLL_S=${CL_POLL_S:-5}
SETTLE_S=${CL_SETTLE_S:-15}
MAX_RESTARTS=3               # per boot, so a broken mcservice cannot cause a restart loop
LOG_MAX_BYTES=16384
KILL_WAIT_S=5

JMCS="$1"
[ -n "$JMCS" ] || exit 0
log() {
    if [ "$($BB stat -c %s "$LOG" 2>/dev/null || echo 0)" -gt $LOG_MAX_BYTES ]; then
        $BB tail -n 100 "$LOG" > "$LOG.tmp" && mv -f "$LOG.tmp" "$LOG"
    fi
    echo "$($BB date +%s) up $($BB cut -d' ' -f1 /proc/uptime) $*" >> "$LOG"
}
jmcs_alive() { kill -0 "$JMCS" 2>/dev/null; }
mcs_pid() { $BB pidof "$MCS"; }

# Baseline: the mcservice this jmcs attached to (wait for one at early boot).
base=""
while [ -z "$base" ]; do
    jmcs_alive || exit 0
    base="$(mcs_pid)"
    [ -n "$base" ] || sleep $POLL_S
done
log "armed: jmcs pid $JMCS, mcservice pid $base"

while jmcs_alive; do
    sleep $POLL_S
    [ -e $D/cp_disable ] && exit 0
    cur="$(mcs_pid)"
    if [ -z "$cur" ] || [ "$cur" = "$base" ]; then
        continue
    fi
    # mcservice was replaced. Wait until the new one stays up, since it can die again at once.
    sleep $SETTLE_S
    jmcs_alive || exit 0
    now="$(mcs_pid)"
    if [ -z "$now" ] || [ "$now" != "$cur" ]; then
        log "mcservice still restarting ($base -> $cur -> ${now:-none}); waiting"
        continue
    fi
    done_n="$(cat $COUNT 2>/dev/null || echo 0)"
    if [ "$done_n" -ge $MAX_RESTARTS ]; then
        log "mcservice restarted ($base -> $now); jmcs restart limit $MAX_RESTARTS reached this boot, leaving it"
        base="$now"
        continue
    fi
    echo $((done_n + 1)) > $COUNT
    log "mcservice restarted ($base -> $now); restarting jmcs pid $JMCS ($((done_n + 1))/$MAX_RESTARTS)"
    kill "$JMCS"
    sleep $KILL_WAIT_S
    if jmcs_alive; then
        log "jmcs pid $JMCS ignored SIGTERM; sending SIGKILL"
        kill -9 "$JMCS"
    fi
    exit 0
done
