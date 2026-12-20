#!/bin/bash
# Offline check of src/scripts/cl_watchdog.sh: a fake busybox serves mcservice's pid from a file
# and a sleeping process stands in for jmcs.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT
mkdir -p "$work/cl_boot"
cat > "$work/bb" <<'BB'
#!/bin/sh
cmd="$1"; shift
case "$cmd" in
    pidof) cat "$(dirname "$0")/mcs.pid" 2>/dev/null ;;
    cut) echo 1.00 ;;   # uptime
    *) exec "$cmd" "$@" ;;
esac
BB
chmod +x "$work/bb"
export CL_DIR="$work" CL_BB="$work/bb" CL_WD_COUNT="$work/count" CL_POLL_S=1 CL_SETTLE_S=2

start() {  # start <restart count>: dummy jmcs plus watchdog, mcservice pid 100
    rm -f "$work/cl_boot/watchdog.log"; echo "$1" > "$work/count"; echo 100 > "$work/mcs.pid"
    sleep 60 & jmcs=$!
    sh src/scripts/cl_watchdog.sh "$jmcs" & wd=$!
    sleep 1.5
}
finish() {  # finish <name> <expect: killed|alive>
    local got
    for _ in $(seq 1 12); do kill -0 "$jmcs" 2>/dev/null || break; sleep 0.5; done
    if kill -0 "$jmcs" 2>/dev/null; then got=alive; else got=killed; fi
    kill "$jmcs" "$wd" 2>/dev/null || true; wait 2>/dev/null || true
    [[ "$got" == "$2" ]] || { echo "FAIL: $1: jmcs $got, expected $2"; cat "$work/cl_boot/watchdog.log" 2>/dev/null; exit 1; }
    echo "ok: $1"
}

start 0; finish "mcservice unchanged leaves jmcs alone" alive
start 0; echo 200 > "$work/mcs.pid"; finish "mcservice replaced and stable restarts jmcs" killed
grep -q 'restarting jmcs pid' "$work/cl_boot/watchdog.log" || { echo "FAIL: no restart log line"; exit 1; }
[[ "$(cat "$work/count")" == "1" ]] || { echo "FAIL: restart not counted"; exit 1; }
start 0; rm -f "$work/mcs.pid"; finish "mcservice stopped (no pid) does nothing" alive
start 0; echo 200 > "$work/mcs.pid"; sleep 1.5; echo 300 > "$work/mcs.pid"; sleep 1.5; echo 400 > "$work/mcs.pid"
finish "mcservice crash loop: waits, then restarts once it stays up" killed
grep -q 'still restarting (100 -> 200 -> 300)' "$work/cl_boot/watchdog.log" || { echo "FAIL: did not wait out the crash loop"; exit 1; }
grep -q 'restarted (100 -> 400)' "$work/cl_boot/watchdog.log" || { echo "FAIL: did not act on the settled pid"; exit 1; }
start 3; echo 200 > "$work/mcs.pid"; finish "restart limit per boot respected" alive
grep -q 'limit 3 reached' "$work/cl_boot/watchdog.log" || { echo "FAIL: no limit log line"; exit 1; }
echo "watchdog checks passed"
