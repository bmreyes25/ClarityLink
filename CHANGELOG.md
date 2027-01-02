# Changelog

Versions follow `VERSION` (MAJOR.MINOR.PATCH, shown on the unit in `/data/local/tmp/claritylink.version`, the module's
versionName `claritylink-X.Y.Z`, `cl_boot/starts.log` and each boot snapshot).

## [Unreleased]

- README: Honda Hack 8.0 (wireless CarPlay and cluster maps, announced 2026-12-31), the vehicles Honda Hack supports, and
  a warning not to install it over ClarityLink.
- README: parked test of Honda Hack 8.0.2 on the reference Clarity, with ClarityLink removed (2027-01-01). Wireless CarPlay and
  the cluster map both worked; not tested while driving.

## [0.1.5] - 2026-12-29

Settings, documentation and version number only: the hook and module code are the same as 0.1.4. The new layout file is on the car; the unit
still reports 0.1.4 until the next install.

- Smaller turn card on the cluster: 282×70 px instead of 450×96, with the full street name and more of the map visible.
  `gen_info_override.py` now has a full default layout per view; the card views use an 800×262 stream shown in the same
  584×192 window. Chosen on the car on 2026-12-29, parked; not yet checked while driving. `--view map` is unchanged.

## [0.1.4] - 2026-12-24

Installed on the car on 2026-12-29. First restart: one jmcs start, CarPlay and the map up at about 68 s, no crash. The
phone did not report a second music library that time, so the crash fix itself has not been exercised on the car.

- CarPlay dying while it connects ("confirm your phone is connected"): a factory jmcs crash, seen six times since
  2026-12-19 with the same record (`iap2_storage_detach`, address 0x20d0 to 0x20d2). When the iPhone reports its music
  library a second time, jmcs refuses the second one and then cleans up with the library's number where a pointer
  belongs. `src/native/iap2_fix.c` patches two places in jmcs at start: the second library is skipped, and the wrong
  clean-up call is removed (the correct one follows it). It checks the firmware bytes first and changes nothing if
  they differ. New `tests/test_iap2_fix.py` reproduces the crash in jmcs's own code and shows it gone.
- Recovery after any jmcs crash during a connection: the iPhone stays in CarPlay mode and the new jmcs never sees it.
  `cl_usbwake.sh` now power-cycles the phone's port once when jmcs has restarted, the port is still in that mode and no
  CarPlay connection follows within 15 s (60 s after an adapter). Done by hand on 2026-12-24, this brought CarPlay back
  on both screens in about 10 s.
- Turn-by-turn on the cluster, off by default: `gen_info_override.py --view map-card` asks Apple Maps for the map with
  its turn card, `--view card` for the card alone (`map` stays the
  default). Seen on the car on 2026-12-29, parked with a route running; the card sits inside the visible part of the
  cluster with a safe area of x 62, width 464, now the default for both card views.
- USB rescue: after one power-cycle it waits 60 s before a second one. On three drives (2026-12-25 and 12-26) a wireless
  adapter, probably, was used after a cable session and got two power cuts about 20 s apart, less than the 31 s it needs
  to start. CarPlay did not come up on those drives; whether the cuts were the only reason is not known.

## [0.1.3] - 2026-12-24

Installed on the car on 2026-12-24. After the restart CarPlay came up on both screens only after a factory `jmcs` crash
and a manual power-cycle of the phone's port (see README, "Still open"). The resource saver stopped Garmin; the new
restart and USB limits have not been exercised on the car yet.

- CarPlay staying dead ("no device") after several drives until a unit restart: the watchdog's limit of 3 jmcs restarts counted per
  boot, but car-off only suspends the unit, so one boot lasts for days and most car-offs use one up. The limit ran out
  on 2026-12-22, 12-23 and 12-24, and each time the next CarPlay session came only after a unit restart. The kernel
  log kept from 12-24 confirms it: after each refused restart the phone or adapter was detected on USB, but jmcs never
  took it over. The limit is now 8 per 30 minutes, so several short stops in a row cannot use it up, and a restart held
  back by it still happens once the window has room.
- Wireless CarPlay adapters after a wake: the USB rescue cut an adapter's power twice while it was still starting up
  (2026-12-22). When the last CarPlay session was single-screen, as adapters are, it now waits 60 s instead of 15 s.
- The resource saver (stops the factory Garmin app, off unless enabled) now runs after every wake, not only once per
  boot: the factory restarts Garmin at each car-off, so it was running again, as the largest app in memory (about
  52 MB), on every drive after the first. It leaves the app alone when it is on screen and stops it at most twice per
  wake.
- The USB rescue's limit of 6 power-cycles is per hour instead of per boot, for the same reason as the watchdog's.
- Documented why there is no cluster map through a wireless adapter (`docs/STABILITY.md`).

## [0.1.2] - 2026-12-21

- Phone not detected after a long sleep (30 min, overnight): the head unit powered the iPhone port back up and never
  saw the phone again until a restart. New `cl_usbwake.sh` (once per boot, own session): after each wake, if after
  15 s there is neither an iPhone on the port nor a CarPlay session, it power-cycles the port for 2 s through the
  factory power driver under its own request name (2 per wake, 6 per boot, power always restored, cold boots left
  alone). The power-cycle was verified on the car: the phone was back in under 4 s and CarPlay returned on both
  screens.
- `BroadcastGuard` now covers the CarPlay and navigation services too, not only mcservice: the same factory
  "broadcast left open" bug crashed the CarPlay app five times, carplayapservice once and the navigation service
  once (in `updateTimeZone`, a likely cause of the wrong clock after start-up) on 2026-12-20. It tracks which thread
  began each broadcast and waits up to 200 ms before closing one that another live thread owns.
- The hook is preloaded into jmcs only: the wrapper used to export `LD_PRELOAD` to every helper and busybox call
  (1,222 "loaded" lines, which pushed real events out of the capped hook log); the hook also clears it for jmcs's own
  children.
- Cluster viewer send timeout 0.5 s to 2 s, so short cluster-app pauses no longer drop the viewer. A drop followed by
  a reconnect after the GOP buffer has filled is what leaves the map garbled until CarPlay restarts; the full fix
  (asking the iPhone for a new keyframe) is on the roadmap.
- Boot snapshot records the factory early-camera screen hand-off; bug collection grabs the new logs.

## [0.1.1] - 2026-12-19

- CarPlay dead after the car sat off: root cause is a factory mcservice bug (a broadcast left open when a listener
  fails, then `IllegalStateException` on every later broadcast, crashing mcservice or aborting its native
  callbacks). New `BroadcastGuard` (Xposed, mcservice only) closes a leaked broadcast on its main listener list; new
  `cl_watchdog.sh` restarts jmcs when mcservice is replaced under it (15 s settle, 3 per boot). Verified with two
  simulated mcservice crashes on the car.
- Helpers (`cl_conserve.sh`, `cl_bootlog.sh`, watchdog) start in their own session so a jmcs restart no longer kills
  them; `cl_bootlog.sh` takes one snapshot per boot via a tmpfs lock, records the watchdog and guard logs, and drops
  CarPlay GPS lines. `eval/collect_bug_logs.sh` grabs the watchdog log, guard log and version.
- Build versioning: `VERSION` file, module versionName/versionCode from it, version on the unit and in logs.
- Roadmap: turn-by-turn instructions on the cluster noted for a later build.

## [0.1.0] - 2026-12-19

First numbered build: everything below, up to the boot launcher and the cluster key-wait fix.

- Startup bug fixed (CarPlay "no device connected" after a restart): boot persistence now installs a launcher as
  `/system/bin/jmcs` (stock binary kept as `jmcs.stock`) so the hook loads when init starts jmcs, instead of a boot
  block that killed jmcs about a minute into boot and crashed the factory media stack. `restore_stock.sh` handles the
  launcher and adds a one-boot stock switch (`/dev/.cl_stock`); `deploy.sh` no longer restarts jmcs when the launcher
  is installed. New on-unit boot recorder `cl_bootlog.sh` (one filtered snapshot per boot, keeps 6) and more evidence
  in `eval/collect_bug_logs.sh` (`last_kmsg`, boot snapshots, crash-file list). `docs/CARPLAY-R15.md` surveys
  CarPlay R15 features for later.
- Cluster map missing after a fresh boot: the hook gave up waiting for the main screen's key after 30 s and dropped
  a frame, which put AES-CTR out of step for the whole session. It now waits for the key as long as the session
  lasts (it arrived after 34 s on the first boot with the launcher). Verified in the car: key after 26 s, map shown.

- Edge fades off by default (`fadeH=0`, `sideFadeW=0`): the cluster masks the edges anyway and the fades looked soft.

- Cluster visible area measured with a calibration grid (`eval/make_grid_h264.sh`, `CLIP=` support in
  `eval/run_render_eval.sh`): x ≈ 38–543, full page height, digits cover the middle above y ≈ 18. Smaller frames were
  tried and rejected (Apple Maps labels follow the map to the frame edge); the default stays 584×192 at y=20.
- Issue #234 diagnostic build 2 (not yet verified on the car): the map also pauses for 4 s when the CarPlay screen
  starts a handover (`pauseOnCarPlayHandover`), catch-up frames after a reconnect are decoded but not drawn, socket
  buffers cut from 1 MiB to 256 KiB, and `eval/bug_capture.sh` records per-process and per-thread CPU (no more
  `top`) for `eval/analyze_capture.py`. New opt-in resource saver `src/scripts/conserve.sh` force-stops the factory
  Garmin navigation app once per boot while the hook is on. `gen_info_override.py --fps` accepts 15/20/24.
- Build 3: during a camera or handover the map now freezes (decoding continues, drawing stops) instead of releasing
  the decoder (`cameraFreezeMap`), because reconnects replayed a stale, capped GOP and showed blocky artifacts; the
  hook logs when its GOP buffer overflows. `eval/analyze_capture.py` limits events to the capture window.

- Issue #234 fix candidate (not yet verified on the car): the map pauses while any factory camera view is shown
  (the second decoder and the overlay are released, and the factory page returns), and decode threads drop to normal
  priority. Diagnostics: timestamped hook log, `suggestUI` request events, a runtime switch for the `suggestUI` override
  (`/data/local/tmp/cp_suggestui_stock`), memory and load snapshots in the module log, `eval/bug_capture.sh` and
  `eval/collect_bug_logs.sh`.

- Smoother live map under load: 1 MiB TCP receive window on the stream-111 socket and 1 MiB send buffer with a
  500 ms send timeout on `@cp_s111`, so short cluster-side stalls no longer throttle the iPhone (a stuck viewer is
  dropped and resynced from the last IDR). The module reads through a 64 KiB buffer and reuses one packet buffer,
  removing per-frame allocations and Dalvik GC pauses. Offline checks pass; not yet measured on the car.
- `docs/INSTALL.md`: script paths corrected to `src/scripts/`.

- Hide the factory voice-command prompt on the cluster during CarPlay Siri sessions
  (`suppressSiriPrompt` in `src/scripts/np_style.cfg`). Implemented; not yet verified on the car.
- Repository consolidated around the working implementation (CL-RELEASE-02). The research phase is preserved at tag
  `research-archive-2026-12-17`.

## [0.1.0] — 2026-12-17

First car-verified version (one 2018 Clarity PHEV Touring, firmware 1.F1A2.45).

- Type111 second-screen negotiation with the stock receiver; live Apple Maps on the instrument cluster.
- jmcs firmware guard (prologue bytes checked before patching); key-based parsing of the SETUP reply and stream ID.
- Port 50111 limited to the CarPlay peer; no packet logging, SETUP dumps or decrypted-video debug ports; key material
  wiped after use.
- Cluster decoder threads at display priority; frame-timing log.
- Staged, reversible install; preflight on firmware and jmcs SHA-256; hook verification with automatic restore.
- jmcs-free rendering test with synthetic H.264; offline test suite.
