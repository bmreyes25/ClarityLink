#!/bin/bash
# Offline verification. Touches no head unit.
# Firmware-specific checks run only when CLARITYLINK_JMCS (stock jmcs binary) and
# CLARITYLINK_SYSTEM_TAR (archived /system tar) point at your own unit's files;
# otherwise they print SKIP. CI runs everything else.
set -euo pipefail
cd "$(dirname "$0")/.."
echo "== public-safety gate";        python3 -I tests/check_publication.py --self-test && python3 -I tests/check_publication.py
echo "== native build";              bash src/native/build.sh
echo "== native imports vs API 17";  bash tests/check_native_imports.sh
echo "== jmcs offsets and guard";    python3 -I tests/check_offsets.py
echo "== music library crash fix";    "${CLARITYLINK_PYTHON:-python3}" tests/test_iap2_fix.py
echo "== module build";              bash src/xposed/build.sh >/dev/null 2>&1 && echo built
echo "== module package";            bash tests/check_dex.sh
echo "== /info generator";           python3 -I -W ignore tests/test_gen_info_override.py 2>&1 | tail -1
echo "== SETUP reply reader";        python3 -I -W ignore tests/test_setup_reply.py 2>&1 | tail -1
echo "== privacy and network";       bash tests/check_privacy.sh
echo "== rendering eval kit";        bash tests/check_eval.sh
echo "== boot persistence edit";     bash tests/check_persistence.sh
echo "== CarPlay recovery watchdog";  bash tests/check_watchdog.sh 2>&1 | grep -v Terminated
echo "== USB wake rescue";            bash tests/check_usbwake.sh 2>&1 | grep -v Terminated
echo "== resource saver";             bash tests/check_conserve.sh
echo "== shell scripts"
shellcheck -x -S warning src/native/build.sh src/xposed/build.sh src/scripts/*.sh tests/*.sh eval/*.sh
shellcheck -s sh -S warning src/scripts/jmcs_wrapper.sh src/scripts/cl_conserve.sh src/scripts/cl_bootlog.sh src/scripts/cl_watchdog.sh src/scripts/cl_usbwake.sh src/scripts/jmcs_launcher.sh src/recovery/recovery.sh eval/diag.sh
echo "ALL OFFLINE CHECKS PASSED"
