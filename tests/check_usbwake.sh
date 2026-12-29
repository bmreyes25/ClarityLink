#!/bin/bash
# Offline check of src/scripts/cl_usbwake.sh against a fake sysfs tree: usb1 present means the car
# is on, usb3 absent means CarPlay holds the port, 3-1 is the iPhone on the port. The power
# driver files are plain files, so each write leaves the request name behind.
# Cases wait on real timers, so the groups run side by side: check_usbwake.sh [basic|adapter|limits|restart]
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# == 0 ]]; then
    pids=(); failed=0
    for group in basic adapter limits restart; do bash tests/check_usbwake.sh "$group" & pids+=($!); done
    for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
    [[ $failed == 0 ]] || exit 1
    echo "usb wake rescue checks passed"; exit 0
fi
work="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT
cat > "$work/bb" <<'BB'
#!/bin/sh
cmd="$1"; shift
case "$cmd" in
    cut) cat "$(dirname "$0")/uptime" ;;
    *) exec "$cmd" "$@" ;;
esac
BB
chmod +x "$work/bb"
sys="$work/sys"; usb="$sys/bus/usb/devices"; pm="$sys/devices/platform/melco_pm"
log="$work/cl_boot/usbwake.log"
export CL_DIR="$work" CL_BB="$work/bb" CL_SYS="$sys" CL_POLL_S=1 CL_GRACE_S=2 CL_OFF_S=0 CL_CONFIRM_S=1 CL_SLOW_GRACE_S=8
echo 5000.25 > "$work/uptime"

start() {  # start <usb entries...>: car off at first, fresh tree and log, then the rescue script;
           # usb1 in the list is added a second later, as when the car wakes
    rm -rf "$sys" "$work/cl_boot" "$work/lock"; mkdir -p "$usb" "$pm"
    : > "$pm/usb1_vbus_off_req"; : > "$pm/usb1_vbus_off_drop"
    local wake=0
    for e in "$@"; do if [[ "$e" == usb1 ]]; then wake=1; else mkdir -p "$usb/$e"; fi; done
    CL_USBWAKE_LOCK="$work/lock" sh src/scripts/cl_usbwake.sh & rescue=$!
    if [[ $wake == 1 ]]; then sleep 1; mkdir -p "$usb/usb1"; fi
}
stop() { kill "$rescue" 2>/dev/null || true; wait "$rescue" 2>/dev/null || true; }
cycles() { grep -c 'power-cycling it' "$log" 2>/dev/null || true; }
expect() {  # expect <name> <cycles> [log text]
    local got; got="$(cycles)"
    [[ "$got" == "$2" ]] || { echo "FAIL: $1: $got power-cycles, expected $2"; cat "$log"; exit 1; }
    if [[ -n "${3:-}" ]]; then grep -q "$3" "$log" || { echo "FAIL: $1: no '$3' in log"; cat "$log"; exit 1; }; fi
    echo "ok: $1"
}

if [[ $1 == basic ]]; then
start usb1;              sleep 4; stop; expect "CarPlay running: port left alone" 0
rm -rf "$sys" "$work/cl_boot" "$work/lock"; mkdir -p "$usb/usb1" "$usb/usb3" "$pm"
CL_USBWAKE_LOCK="$work/lock" sh src/scripts/cl_usbwake.sh & rescue=$!
sleep 5; stop; expect "cold boot with no phone: left alone" 0 "armed (car on)"
start usb1 usb3 3-1;     sleep 4; stop; expect "iPhone on the port: left alone" 0
start usb1 usb3
# The phone comes back once our power-on request lands, as on the car.
( for _ in $(seq 1 40); do grep -q claritylink "$pm/usb1_vbus_off_req" && grep -q claritylink "$pm/usb1_vbus_off_drop" && { mkdir -p "$usb/3-1"; exit; }; sleep 0.2; done ) &
sleep 6; stop; expect "phone missing after wake: one power-cycle brings it back" 1 "iPhone back after port power-cycle 1"
grep -q claritylink "$pm/usb1_vbus_off_req" || { echo "FAIL: power-off request not written by name"; exit 1; }
start usb1 usb3;         sleep 24; stop; expect "no phone at all: two power-cycles, then stops" 2 "leaving it"
grep -q claritylink "$pm/usb1_vbus_off_drop" || { echo "FAIL: power not restored by name"; exit 1; }
start usb3;              sleep 2; mkdir -p "$usb/usb1"; sleep 1; rm -rf "$usb/usb1"; sleep 4; stop
expect "car turned off during the wait: no power-cycle" 0
start usb1;              sleep 1; rm -rf "$usb/usb1"; sleep 2
mkdir -p "$usb/usb3" "$usb/usb1"; sleep 5; stop
[[ "$(cycles)" -ge 1 ]] || { echo "FAIL: second wake not checked"; cat "$log"; exit 1; }
echo "ok: each wake is checked again"
cat > "$work/cl_conserve.sh" <<'SAVER'
#!/bin/sh
echo "$*" >> "$(dirname "$0")/saver.log"
SAVER
chmod +x "$work/cl_conserve.sh"
start usb1;              sleep 3; stop
[[ "$(cat "$work/saver.log" 2>/dev/null)" == "90 wake" ]] || { echo "FAIL: resource saver not run once per wake"; exit 1; }
echo "ok: wake runs the resource saver"
start usb1; sleep 1
CL_USBWAKE_LOCK="$work/lock" sh src/scripts/cl_usbwake.sh & second=$!
sleep 1; if kill -0 "$second" 2>/dev/null; then echo "FAIL: second instance kept running"; exit 1; fi
stop; echo "ok: one instance per boot"
fi

if [[ $1 == adapter ]]; then
# A wireless adapter starts up slower than an iPhone; the hook log shows which one was last in use.
hook="$work/cp_p2.log"
echo '1 [cp_p2] OVERRODE SETUP1 with enabledFeatures=[altScreen]!' > "$hook"
echo '2 [cp_p2] accept port=5000 cfd=21' >> "$hook"
start usb1 usb3;         sleep 6; mkdir -p "$usb/3-1"; sleep 2; stop
expect "wireless adapter still starting: not power-cycled" 0
echo '3 [cp_p2] OVERRODE SETUP1 with enabledFeatures=[altScreen]!' >> "$hook"
start usb1 usb3;         sleep 6; stop; expect "wired iPhone last: normal short wait" 1
# Adapter plugged in after a cable session: the first power-cycle comes early, but the adapter
# then gets its full start-up time (2026-12-25 and 12-26: a second one came 18 s later).
start usb1 usb3;         sleep 10; mkdir -p "$usb/3-1"; sleep 3; stop
expect "adapter after a cable session: not power-cycled a second time" 1 "iPhone back after port power-cycle 1"
rm -f "$hook"
fi

if [[ $1 == restart ]]; then
# jmcs crashed while the iPhone was switching to CarPlay: the port stays in device mode (no usb3)
# and the new jmcs never sees the phone. jmcs_wrapper.sh leaves the flag file on a restart.
hook="$work/cp_p2.log"; flag="$work/restarted"
export CL_JMCS_RESTARTED="$flag"
dual() { printf '1 [cp_p2] accept port=5000 cfd=21\n2 [cp_p2] OVERRODE SETUP1 with enabledFeatures=[altScreen]!\n'; }
crashed() { dual > "$hook"; echo '3 [cp_p2] loaded pid=2845' >> "$hook"; : > "$flag"; }
start usb1; sleep 4; crashed; sleep 7; stop
expect "jmcs restarted, phone stuck in CarPlay mode: one power-cycle" 1 "jmcs restarted"
[[ ! -e "$flag" ]] || { echo "FAIL: restart flag not cleared"; exit 1; }
start usb1; sleep 4; crashed; sleep 1; echo '4 [cp_p2] accept port=5000 cfd=20' >> "$hook"; sleep 5; stop
expect "jmcs restarted and CarPlay came back by itself: left alone" 0
start usb1; sleep 4; crashed; mkdir -p "$usb/usb3"; sleep 6; stop
expect "jmcs restarted, port back in host mode: left alone" 0
start usb1; sleep 4; crashed; rm -rf "$usb/usb1"; sleep 6; stop
expect "jmcs restarted at car-off: left alone" 0
fi

if [[ $1 == limits ]]; then
export CL_GRACE_S=1 CL_SLOW_GRACE_S=1
wake_again() { rm -rf "$usb/usb1"; sleep 2; mkdir -p "$usb/usb1"; sleep "$1"; }
start usb1 usb3; sleep 8; wake_again 8; wake_again 8; wake_again 5
expect "six power-cycles in an hour: limit holds" 6 "limit 6 per"
echo 9000.00 > "$work/uptime"; wake_again 10; stop
expect "an hour later the limit starts over" 8
fi
