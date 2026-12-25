# Validation: what has been verified, and how

Date: 2026-12-17. Revision 3 adds the Ghidra protocol verification (§A2). Revision 2 added the privacy, network and rendering-test fixes.

> **Update 2026-12-19.** Sections below record the 2026-12-17 baseline. Since then ClarityLink has been deployed on the
> reference car: the receiver hook runs, the #234 camera fix is verified (20 camera switches, no CarPlay crash, Siri
> prompt hidden 3 of 3), and boot persistence is installed. With persistence, `/system/bin/jmcs` is a launcher and
> the stock binary is kept, hash-verified, as `/system/bin/jmcs.stock`; factory APKs are still unmodified. The first
> restart with the launcher connected CarPlay with no crashes. The second, with the hook's key-wait fix, also
> brought up the cluster map (verified 2026-12-19). Current status: [docs/STABILITY.md](STABILITY.md).

Baseline (2026-12-17): nothing deployed, no receiver interception active, no boot persistence installed. The
factory receiver and factory APKs were unmodified; the native hook is the project's own LD_PRELOAD library.

Evidence classes:

- **Verified offline**: an automated check on the Mac passes.
- **Static**: from reading code or decompiled factory code.
- **Hardware**: needs the car; not yet observed.
- **Owner-stated**: your instruction, recorded as an assumption until observed.

Artifacts checked, all built 2026-12-17:

| Artifact | SHA-256 |
|---|---|
| `src/native/build/libcp_p2.so` | `a93ca4c7754eea8ea57a49bc00c737693fac12524c3cce687a3318e13fe9fd42` |
| `src/xposed/build/coolui-s111.apk` | rebuilt on every test run (zip timestamps change); contents verified by `tests/check_dex.sh` |
| `eval/build/fixture_server` | `27d1c92eb60e3fb93a12669a85cb54fe84eb0d027dfed3eb57394c452266fc7a` |
| `eval/build/synthetic_584x192_30.h264` | `d8fe29841c325167752d8042d25fd1fb7a4ebde0d4417fac1cdcf7e60b46c6d1` |

## A. Fixes in this revision: verified offline

| Finding (revision 1) | Fix | Verification |
|---|---|---|
| Popup hooks not needed; suppressed factory volume feedback | All 10 suppression hooks removed. The module now hooks only `Application.attach` and `MainScreenControl.showMainScreenCommon`. | `tests/check_dex.sh`: no `PopupSuppressor`, exactly 2 `XposedBridge.hookMethod` call sites in the DEX |
| RTSP packet contents logged | `log_packet` removed. The log holds events only. The first-frame check logs NAL length and type, not bytes. | `tests/check_privacy.sh`: no `log_packet`, no `%02x` buffer dumps |
| SETUP plists dumped every session | `cp_setup110.bin` and `cp_setup111.bin` removed. `cp_info_orig.bin` is written only while no override exists. | same check: one `dump_file` call, gated on `INFO_OVERRIDE_PATH` |
| Decrypted-video debug ports and `.h264` dump | 50112/50113 listeners and the dump removed from the code | same check: the only `htons` port is 50111; no stale strings in the built `.so` |
| 50111 open to any host, Wi-Fi included | Accepts only the peer address of the control connection that negotiated stream 111 (IPv4 mapped to IPv6); others are closed | same check (static presence). **Hardware:** that the iPhone's data connection really comes from the control peer address |
| Key material lifetime | Derived key, IV and AES context wiped after use; master key wiped when the control connection closes | same check |
| Recovery needed `pm` (system_server) to remove the module | `recovery.sh` falls back to deleting `/data/app/cn.autohack.coolui-{1,2}.apk`. It also deletes `cp_p2.log` and `cp_info_orig.bin`. | shellcheck only (see §C) |
| Layout differed from upstream | Restored upstream tree: `src/xposed/src/dev/autohack/cluster111/Cluster111Hook.java` (one file, nested classes) and `src/scripts/np_style.cfg` | `tests/check_dex.sh` entry point `dev.autohack.cluster111.Cluster111Hook`; build passes `-Xlint -Werror` |
| No jmcs-free way to test rendering | `eval/`: synthetic clip generator, `fixture_server` (ARM, API 17 libc), `run_render_eval.sh`, `analyze_log.py` | `tests/check_eval.sh`: clip is 584×192 Constrained Baseline, 600 frames; the fixture parser agrees (20 IDR, starts on IDR, SPS config); fixture imports resolve in the Clarity libc; analyzer tests pass |

Full suite, `bash tests/run_all.sh`, 2026-12-17: **ALL OFFLINE CHECKS PASSED**.

| Check | Result |
|---|---|
| native imports | 32/32 in Clarity libc/libdl |
| fixture imports | 28/28 in Clarity libc/libdl |
| jmcs offsets and firmware guard | match jmcs `cbc7ba88…` |
| DEX | 20 classes, API 17, v1-signed |
| /info generator | 10/10, including the round trip through hook.c's UUID patch |
| privacy and network | PASS |
| rendering eval kit | PASS |
| persistence edit | PASS on the archived `install-recovery2.sh` |
| SETUP reply reader | 6/6 (ASan/UBSan, fuzzed) |
| shellcheck | clean |

## A2. Ghidra protocol verification (revision 3)

Every hook.c assumption about jmcs internals was checked in your Ghidra project (read-only copy). The full table is
in COMPATIBILITY.md, "Protocol behaviour checked in the Ghidra project".

Confirmed:

- RTSP I/O goes only through interposed calls.
- The control channel is plaintext.
- The master key is captured from `AirPlayReceiverSessionSetup`.
- The Type111 frame header is 0x80 bytes, with opcode 0 encrypted using a single AES context.
- An unknown `/command` gets 422.
- The AirTunes version is 210.81.
- An unsupported stream type is skipped and the status stays 200.

Fixed: two position-based parsers are now key-based.

| Parser | Verification |
|---|---|
| SETUP reply port extraction (also refuses a reply with any key besides `eventPort` and `timingPort`) | `tests/test_setup_reply.py`, 6/6, compiled from hook.c with ASan/UBSan: both key orders, 1- and 2-byte ints, 128-bit ints, extra keys, missing keys, 600 fuzzed or truncated inputs |
| `streamConnectionID` | same test file |

Unchanged from revision 1 and still verified: firmware 1.F1A2.45, jmcs identity and offsets, entry bytes, and the
Ghidra function boundaries at 0x288d18, 0x28d9b4 and 0x28d9dc.

Note: `Cluster111Hook.java` is 854 lines, above the usual 800-line guideline. It is one file on purpose, to match
the upstream layout.

## B. Outstanding hardware validation

| Area | Status | How to close it |
|---|---|---|
| Module loads in externaldisplay | **Verified on the car, 2026-12-17:** `externaldisplay attached` and `hooked MainScreenControl.showMainScreenCommon` on every boot | Stage 1 (done) |
| Module undo (`adb uninstall` + power cycle) | **Verified on the car, 2026-12-17:** the package is gone and the unit boots normally | Stage 1 (done) |
| Blank center screen after `adb reboot` | **Verified on the car, 2026-12-17: not the module.** It happens with the module removed too. Use a car power cycle instead. | resolved |
| Factory unchanged without a stream (nav page, volume popup, Door Open, CarPlay) | **Verified on the car, 2026-12-17** (owner: "everything was standard when the module was installed"). Quiet-wait build confirmed: one `waiting` line per boot. | Stage 1 (done) |
| Display 1 rendering and end-of-stream restore | **Verified on the car, 2026-12-17** (`eval/results/20261217-202948`): connected, window mounted, Tegra MediaCodec in externaldisplay, first frame ~100 ms after decoder start, **30.1 fps** rendered for 58.9 s (1,766 frames), no corruption in video frames, factory nav page restored | Stage 1b (done) |
| Page switching and Door Open during a stream | **Verified on the car, 2026-12-17** (`eval/results/20261217-203554`): page changes hide and restore the map; the Door Open warning shows over the map | Stage 1b (done) |
| Factory volume feedback during a stream | Hardware: not yet observed | next Stage 1b run |
| Two decoders at 30 fps with factory CarPlay active | **Verified on the car, 2026-12-17** (`eval/results/20261217-203405`): 30.2 fps rendered over 59.1 s with CarPlay on the center screen. Per-frame timing (`eval/results/20261217-204320`, CarPlay running, 70 s clip with no loop): sender perfectly paced (max 1 ms late), but decoder output is bursty, with worst gap 146 ms, 68 gaps over 50 ms and 39 over 100 ms in 59 s; average still 30.1 fps. Not noticeable to the owner with the test pattern. **Cause isolated:** without CarPlay the old clip (IDR every 1 s, 3 refs) still gave 61 hitches, one per IDR, as the decoder held ~3 frames and flushed them at each IDR. A CarPlay-like clip (1 ref, IDR every 10 s, `eval/results/20261217-204958`) gave **7 hitches (one per IDR), worst 75 ms, none over 100 ms**, at 30.1 fps. With CarPlay running on the same clip (`eval/results/20261217-205306`): **22 hitches, worst 165 ms, 1 over 100 ms**, still 30.1 fps, so the two decoders compete. Fix: the module's feed and render threads use display priority (`-4`, confirmed in the log) during a stream. With CarPlay running (`eval/results/20261217-205817`): **14 hitches, worst 71 ms, none over 100 ms**, 30.1 fps. 7 are the clip's IDRs; the rest are about one skipped frame every 8 s. Heat not measured. | **Stage 1b done.** Display side accepted. |
| Physical position and crop of 584×192 at y=20 | **Verified on the car, 2026-12-17:** fills the center window between the gauges; speed, POWER/CHARGE, READY/EV, ACC/LKAS, range, odometer and Menu stay visible. Left edge clipped by about 10–15 px under the POWER bezel, inside the 20 px safe-area margin, so no change needed for now | Stage 1b (done) |
| Factory warnings and instruments over the map | **Verified for Door Open, 2026-12-17:** the warning shows over the map, and the instruments stay visible around it. Other warning types not yet observed. | Stage 1b (done for Door Open) |
| Factory volume, steering-switch and track feedback | Hardware; no longer modified by the module | Stage 1b |
| Firmware guard on the live unit, derive hook, RWX `mprotect` (gap G7) | **Verified on the car, 2026-12-17 (Stage 2 Phase A):** `firmware guard: Clarity 1.F1A2.45 jmcs verified`; `hooked derive at 0x4037cd18 (base=0x400f4000)`, so jmcs allowed the patch (**G7 resolved**); `captured AirPlay master key!`; the iPhone sent `updateSessionRequest`. Hook enabled via `su -mm -c`, init sees the bind mount, and `jmcs.real` runs as root. | Phase A (done) |
| iPhone accepts `altScreen`/`viewAreas`; opens stream 111 from the control peer; `DECRYPT_OK` | **Verified on the car, 2026-12-17 (Stage 2 Phase B): the real CarPlay Apple Maps view rendered on the instrument cluster.** Log: `OVERRODE SETUP1` → `OVERRODE /info` → `streamConnectionID read by key` → `OVERRODE SETUP111 with dataPort=50111` → `stream111 client connected` (control-peer check passed) → `AES-CTR key derived` → `frame0 len=66 nal_len=62 nal_type=5 DECRYPT_OK` → `suggestUI 422 -> 200`. Module: connected, decoder at priority -4, 1,800+ frames rendered at 23–34 fps (the iPhone sends frames only when the map changes, so gaps include idle time). | Phase B (done) |
| Type110 continuity: touch, audio, Siri, phone, wheel buttons, reverse camera | Hardware | Stage 2 |
| HID UUID order in a real Clarity `/info` | **Verified, 2026-12-17:** 3 HID devices (Touch Screen, Hard buttons, Telephony) mapped to the hook placeholders; stock main display 800×480 @ 30 fps, 153×92 mm, left unchanged; override 7,824 bytes | Phase A (done) |

On warning priority: carl0sra1n reports that on the Civic the cluster MCU composites gauges and warnings over the
video from the head unit. Separately, static code shows that warnings drawn by `externaldisplay` itself live in a
`TYPE_SYSTEM_OVERLAY` interrupt layer that the map window would sit above. Per your instruction this is not
treated as a blocker. The Stage 1b checks (Door Open, page change) will show which case applies on the Clarity.

## C. Recovery: documented limitations

| Mechanism | What is known | Limitation |
|---|---|---|
| Reboot clears the jmcs bind mount | Standard Linux mount behavior; `/system/bin/jmcs` is never written | Not yet observed on this unit |
| `restore_stock.sh` | Unmounts, restarts jmcs, and checks for `svc=running` | Never run on the unit. Needs adb, root and a running Android. |
| Kill switch `cp_disable` | Launcher and wrapper honor it (static; offline simulation of the launcher's choices) | Needs a shell on the unit to create it |
| `adb uninstall cn.autohack.coolui` + power cycle | **Rehearsed on the car, 2026-12-17: works** | Needs a running system_server and adb. Do not use `adb reboot`: it blanks the center screen on this unit, with or without the module. |
| USB `recovery.sh` | Runs via Honda Hack's `install-recovery2.sh` loop (byte-identical to Honda Hack's template). Works without adb, and now without `pm`. | **Never exercised on this car.** It runs 1–5 minutes after boot and only if init reaches `install-recovery.sh`. It can't help if the unit fails before init services start, which this project doesn't touch. Your root-path research note lists this path as off-limits for its own campaign. Removing the stick is required, because it runs on every boot. |
| Recovery from a failed jmcs start | Init restarts jmcs through the wrapper; any of the above returns it to stock | Not rehearsed. Stage 1's undo rehearsal is the first real evidence. |

Every recovery claim above is **static or script-level** until rehearsed on the car.

## D. Verdict

- **The Android rendering path is ready for isolated laboratory evaluation** (Stage 1 + 1b): synthetic video,
  no jmcs, no CarPlay keys, 584×192 at 30 fps.
- **The native receiver hook (Stage 2)** now has its privacy and network findings fixed and verified offline.
  It stays gated on Stage 1/1b results and the recovery rehearsal.
- **Boot persistence (Stage 3)** was not recommended at the baseline; since 2026-12-19 it runs on the reference car
  as a boot launcher (see the update at the top).

## E. Second car: Thai-market 2017 CR-V (2026-12-25)

Head unit MY16ADA, Android 4.2.2, firmware `1.F195.90`, jmcs `0eb6600ba10e2b0d2e57188c2a765e22e05ffb83109848232f8e95e0e653a638`.
One car, one evening, parked. Not yet checked: long drives with the map active, and wake-ups after a long sleep.

| Area | Result |
|---|---|
| jmcs offsets | Same three functions as the Clarity build at new addresses (derive `0x2903d0`, AES init `0x29506d`, AES update `0x295095`). Identical 8-byte prologues; DWARF parameters and `AirPlayScreenHeader` (0x80, `bodySize`@0, `opcode`@4) match. The Clarity offsets hold different bytes in this binary, so the guard cannot confuse the two. `tests/check_offsets.py` PASS |
| Cluster app | `ContentsTurnByTurnBase$MainScreenControl`, `showMainScreenCommon`, `getMainScreenView` and the Siri prompt hook all present; Display 1 is 800×480 HDMI |
| Stage 1 | Module loaded after a knob restart (`externaldisplay attached`, `hooked MainScreenControl.showMainScreenCommon`, `hooked CarPlay Siri cluster prompt`) |
| Stage 1b | 584×192 synthetic clip at 30.1 fps, without and with factory CarPlay running; factory page restored; Door Open shown over the map; no CarPlay stutter reported |
| Stage 2 | `firmware guard: CR-V 1.F195.90 jmcs verified`, `hooked derive at 0x…3d0`, `altScreen` accepted, `frame0 … DECRYPT_OK`; live map on the cluster at 15–29 fps (wired iPhone). CarPlay touch, audio, Siri, calls and wheel buttons reported working |
| Scaled cluster | An 876×288 synthetic clip played into the 584×192 window scaled to fit at 30 fps. With an 800×264 override (`--width 800 --height 264 --safe-x 27 --safe-y 14 --safe-w 745 --safe-h 236`) the iPhone draws a wider map into the same window, at about 16–20 fps |
| Stage 3 | Launcher installed (`install-recovery2.sh` had no old block and was left unchanged). After a knob restart: `jmcs start … up 4.52 … hook=on`, map shown with no manual step |
| Restart method | Holding the audio power knob gave a real restart (uptime ~180 s). Car off for ~10 minutes only put the unit in standby |
| Wireless CarPlay adapter | No cluster map, as on the Clarity: the adapter does not offer the car a second screen |
| Seen once | CarPlay home screen showed stale cards (Apple Maps frozen, "Not Playing" over the current song) with the `suggestUI` override active; it cleared without a change. Not reproduced |
