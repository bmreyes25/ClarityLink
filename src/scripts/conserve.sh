#!/bin/bash
# Opt-in resource saver for the head unit (issue #234). Needs deploy.sh to have pushed
# cl_conserve.sh. Nothing in /system changes; everything here is undone by "off" plus a reboot.
#   HU_ADDR=<ip>:5555 src/scripts/conserve.sh on [package ...]   # default: the factory Garmin navigation app
#   HU_ADDR=<ip>:5555 src/scripts/conserve.sh now                 # apply this boot as well, without waiting
#   HU_ADDR=<ip>:5555 src/scripts/conserve.sh status
#   HU_ADDR=<ip>:5555 src/scripts/conserve.sh off                 # stop applying at boot; reboot to restore
# "on" makes the unit force-stop the listed packages 90 s after each boot and each time the car
# comes on, while the hook is enabled and unless the app is on screen. Factory navigation is not available while it is stopped; opening
# Navigation on the center screen starts it again for that drive.
set -euo pipefail
cd "$(dirname "$0")"
source ./common.sh
clarity_connect

D=/data/local/tmp
DEFAULT_PACKAGES=(com.honda.displayaudio.navi)

case "${1:-}" in
    on)
        shift
        pkgs=("${@:-${DEFAULT_PACKAGES[@]}}")
        for pkg in "${pkgs[@]}"; do
            [[ "$pkg" =~ ^[A-Za-z0-9_.]+$ ]] || { echo "Error: not a package name: $pkg" >&2; exit 1; }
        done
        hu_su "ls $D/cl_conserve.sh" | grep -q cl_conserve.sh \
            || { echo "Error: $D/cl_conserve.sh missing; run src/scripts/deploy.sh first" >&2; exit 1; }
        cmd="rm -f $D/cl_conserve.list"
        for pkg in "${pkgs[@]}"; do cmd+="; echo $pkg >> $D/cl_conserve.list"; done
        hu_su "$cmd; chmod 644 $D/cl_conserve.list"
        echo "Enabled for every boot while the hook is on: ${pkgs[*]}"
        echo "Apply now as well with: HU_ADDR=$HU src/scripts/conserve.sh now"
        ;;
    now)
        hu_su "rm -f $D/cl_conserve.boot; $D/cl_conserve.sh 0" || true
        hu_su "$BB tail -n 5 $D/cl_conserve.log"
        ;;
    status)
        hu_su "echo == list; cat $D/cl_conserve.list 2>/dev/null || echo off
echo == log; $BB tail -n 10 $D/cl_conserve.log 2>/dev/null
echo == running; for p in \$(cat $D/cl_conserve.list 2>/dev/null); do echo \$p \$($BB pidof \$p || echo stopped); done
$BB grep -E \"^(MemFree|Cached|LowFree):\" /proc/meminfo"
        ;;
    off)
        hu_su "rm -f $D/cl_conserve.list $D/cl_conserve.boot"
        echo "Disabled. Packages stopped this boot start again when opened or after the next real reboot."
        ;;
    *)
        echo "usage: HU_ADDR=<ip>:5555 $0 on [package ...] | now | status | off" >&2; exit 2 ;;
esac
