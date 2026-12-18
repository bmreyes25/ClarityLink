#!/bin/bash
# Static privacy/network checks on native/hook.c and the built library.
set -euo pipefail
cd "$(dirname "$0")/.."
SRC=src/native/hook.c
fail() { echo "FAIL: $1"; exit 1; }

grep -q 'log_packet' "$SRC" && fail "RTSP packet logging still present"
grep -qE 'cp_setup11[01]\.bin|cp_stream111_dec|cp_debug_viewer' "$SRC" && fail "SETUP dumps / debug viewer paths still present"
grep -qE 'htons\(5011[23]\)' "$SRC" && fail "debug TCP viewers (50112/50113) still present"
[[ "$(grep -c 'dump_file(' "$SRC")" == "2" ]] || fail "expected one dump_file call (the /info capture) plus its definition"
grep -q 'if (access(INFO_OVERRIDE_PATH, F_OK) != 0) {' "$SRC" || fail "/info capture not gated on override absence"
grep -q 'memcmp(&peer, &g_ctrl_peer, sizeof(peer)) != 0' "$SRC" || fail "50111 peer check missing"
grep -q 'wipe(g_master_key, sizeof(g_master_key));' "$SRC" || fail "master key not wiped on control close"
grep -q 'wipe(k16, sizeof(k16));' "$SRC" || fail "derived key not wiped"
grep -qE '%02x' "$SRC" && fail "hex dump of buffer contents in a log line"
# Only one TCP listen port left in the binary: 50111 (0xc3bf).
ports="$(grep -oE 'htons\([0-9]+\)' "$SRC" | sort -u | tr '\n' ' ')"
[[ "$ports" == "htons(50111) " ]] || fail "unexpected listen ports: $ports"
source src/scripts/toolchain.sh
LLVM="$LLVM_BIN"
strs="$("$LLVM/llvm-strings" src/native/build/libcp_p2.so)"
grep -qE 'cp_setup|cp_debug_viewer|dec\.h264' <<<"$strs" && fail "stale strings in built library"
echo "PASS: no RTSP/plist logging, no SETUP dumps, no debug viewers, /info capture gated, 50111 peer-restricted, keys wiped"
