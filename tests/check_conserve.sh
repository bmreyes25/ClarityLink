#!/bin/bash
# Offline check of src/scripts/cl_conserve.sh: a fake busybox serves the app's pid from a file, a
# fake am removes it, and a fake /proc says whether the app is in front.
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT
mkdir -p "$work/proc/sys/kernel/random" "$work/proc/70" "$work/proc/71"
echo boot-a > "$work/proc/sys/kernel/random/boot_id"
printf 'MemFree: 100 kB\nCached: 200 kB\n' > "$work/proc/meminfo"
cat > "$work/bb" <<'BB'
#!/bin/sh
cmd="$1"; shift
case "$cmd" in
    pidof) cat "$(dirname "$0")/app.pid" 2>/dev/null ;;
    *) exec "$cmd" "$@" ;;
esac
BB
cat > "$work/am" <<'AM'
#!/bin/sh
echo "$*" >> "$(dirname "$0")/am.log"
rm -f "$(dirname "$0")/app.pid"
AM
chmod +x "$work/bb" "$work/am"
export CL_DIR="$work" CL_BB="$work/bb" CL_AM="$work/am" CL_PROC="$work/proc" CL_SETTLE_S=0 CL_RESTART_CHECK_S=1

app() { echo "$1" > "$work/app.pid"; echo "$2" > "$work/proc/$1/oom_score_adj"; }  # app <pid> <score>
fresh() {  # saver on, new boot, app running in the background
    rm -f "$work/am.log" "$work/cl_conserve.log" "$work/cl_conserve.boot"
    echo com.example.navi > "$work/cl_conserve.list"
    app 70 117
}
expect() {  # expect <name> <force-stops>
    local got; got="$(grep -c 'force-stop com.example.navi' "$work/am.log" 2>/dev/null || true)"
    [[ "${got:-0}" == "$2" ]] || { echo "FAIL: $1: ${got:-0} stops, expected $2"; cat "$work/cl_conserve.log" 2>/dev/null; exit 1; }
    echo "ok: $1"
}
run() { sh src/scripts/cl_conserve.sh "$@"; }

fresh; run 0; expect "boot: app stopped" 1
app 70 117; run 0; expect "same boot, jmcs restarted: not run again" 1
run 0 wake; expect "wake in the same boot: app stopped again" 2
fresh; app 70 0; run 0 wake; expect "app in front: left alone" 0
grep -q 'in use' "$work/cl_conserve.log" || { echo "FAIL: skip not logged"; exit 1; }
fresh; ( sleep 0.5; app 71 117 ) & run 0 wake; wait $!; expect "started again by the factory: stopped once more" 2
fresh; ( sleep 0.5; app 71 0 ) & run 0 wake; wait $!; expect "opened by the driver meanwhile: left alone" 1
fresh; rm -f "$work/app.pid"; run 0 wake; expect "app not running: nothing to stop" 0
fresh; rm -f "$work/cl_conserve.list"; run 0 wake; expect "saver off: does nothing" 0
fresh; touch "$work/cp_disable"; run 0 wake; expect "kill switch: does nothing" 0
echo "resource saver checks passed"
