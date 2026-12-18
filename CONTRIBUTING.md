# Contributing

## Build and test
```bash
export ANDROID_SDK_ROOT=/path/to/android-sdk   # build-tools, platforms;android-17, ndk;23.2.8568313
export JAVA_HOME=/path/to/jdk-17
bash tests/run_all.sh
```
Firmware-specific checks run only if you point them at your own unit's files:
`CLARITYLINK_JMCS=/path/to/jmcs` (stock receiver binary) and `CLARITYLINK_SYSTEM_TAR=/path/to/system.tar`.
They print `SKIP` otherwise, as in CI. Never commit those files.

## Rules
- Keep the firmware/jmcs preflight in every script that changes the head unit.
- No packet or plist logging, no network exposure of decrypted video, no new listening ports.
- Never modify `/system` on disk; changes must be reversible by a reboot.
- Test on the car parked; record what was verified in `docs/VALIDATION.md`.
- Do not use `adb reboot` on the Clarity head unit; power-cycle the car.
- Commits: `type: description` (feat, fix, docs, test, refactor, chore, ci).
- Files adapted from CivicAltScreen stay under its author's terms (see NOTICE).
