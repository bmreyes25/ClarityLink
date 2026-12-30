# Stability and reliability

## Measured (2026-12-17, one car)

| Test | Result |
|---|---|
| Synthetic clip, IDR every 1 s, 3 reference frames | 61 hitches (>50 ms) per minute even without CarPlay: the decoder held ~3 frames and flushed them at each IDR |
| CarPlay-like clip (1 reference frame, IDR every 10 s), no CarPlay | 7 hitches (one per IDR), worst 75 ms, none over 100 ms, 30.1 fps |
| Same clip with CarPlay on the center screen, normal priority (current, since #234) | 22 hitches, worst 165 ms |
| Same, decoder threads at display priority (until #234) | 14 hitches, worst 71 ms, none over 100 ms |
| Live Apple Maps | 1,800+ frames at 23–34 fps; the iPhone sends frames only when the map changes, so gaps include idle time |

The module logs frame gaps every 300 frames; `eval/analyze_log.py` summarises them.

## Camera priority (issue #234)

With the map active, factory CarPlay crashed during camera switches and the camera views stuttered. The cameras now
win: while any factory camera view is shown, the module ends its session, which releases the second decoder and the
map overlay and restores the factory page, and it reconnects 2 s after the camera view closes. The decode threads run
at normal priority. For tracing, `eval/bug_capture.sh` records memory, load, threads and kernel and Android logs
during a drive, and `eval/collect_bug_logs.sh` takes a one-off snapshot. Hook and module log lines share wall-clock
millisecond timestamps. To test without the `suggestUI` override, create `/data/local/tmp/cp_suggestui_stock`.

### Diagnostic build 2 (2026-12-18)

The first fix run showed the map stopping within 10 ms of each camera view, but only after CarPlay's ~3 s pause
timeout, with the CPU at 95-100 % while the map ran (about 40 % without it). Build 2 pauses the map as soon as the
CarPlay screen starts a handover, draws no catch-up frames after a reconnect, uses smaller socket buffers, can stop
the factory navigation app at boot (`src/scripts/conserve.sh`), and records per-process CPU so the cost of each
component can be measured. A lower cluster frame rate can be tried with `gen_info_override.py --fps 20`.

## Startup bug: "no device connected" after a restart (2026-12-19)

Symptom: after a head unit restart CarPlay showed "no device connected" or a connection error; it took up to three
restarts to work. Android's crash records from the failed boots showed the sequence (seconds after power-on):
the iPhone enumerates at 2 s and stock jmcs starts talking to it; at about 56 s the boot block in Honda Hack's
`install-recovery2.sh` bind-mounted the wrapper and killed jmcs; the factory media service then crashed twice
(`libmedia_core_service_jni.so`, CarPlay audio and media-file callbacks), the new jmcs crashed in its iAP2 code
(`iap2_scan_thread`, later `iap2_storage_detach`), and the factory media service (mcservice) died six times with
`beginBroadcast() called while already in a broadcast` (see the next section; earlier notes wrongly put these in the
CarPlay app). No crash stack contained the hook.

Fix: `install_boot_persistence.sh` now installs `jmcs_launcher.sh` as `/system/bin/jmcs`, so init starts the hooked
jmcs at boot and nothing kills it later; the boot block is removed. First restart after the fix (2026-12-19): one
jmcs start at 5 s with the hook, CarPlay connected, no new crash records. The USB "disconnect" at about 56 s still
appears and is the normal CarPlay role switch. `cl_bootlog.sh` records each boot (jmcs starts, crash files,
filtered logcat and dmesg) for further restarts.

Side effect found on that restart: no cluster map. Starting at boot, the main screen's master key arrived 34 s after
stream 111 connected, and the hook waited only 30 s for it. The frame it then dropped put AES-CTR out of step for the
whole session (`frame0 … DECRYPT_SUSPECT`). The hook now waits for the key as long as the session lasts. Verified in the
car on 2026-12-19: after a real restart the hook logged "waiting for the master key", the key arrived 26 s later,
`frame0 … DECRYPT_OK`, and the cluster map showed. One jmcs start, no new tombstones.

Install hardening from review: the installer copies and verifies `jmcs.stock` before the launcher replaces
`/system/bin/jmcs` by atomic rename, so that path never goes missing; `restore_stock.sh --remove-persistence` no longer
fails on a clean `install-recovery2.sh`.

## CarPlay dead after the car sat off: factory media service bug (2026-12-19, v0.1.1)

Symptom: after the car sat off for about 30 minutes, CarPlay would not connect on two cold starts in a row; the center
screen logged "Carplay err". On the second boot the reverse camera was on while CarPlay started. Android's records:
mcservice crashed at 57 s in `mcs_modes_changed_notification_cb` (`dvmAbort` from a class lookup), crashed again at
62 s in `iodev_attach`, and jmcs then panicked in `iap2_scan_thread` and was restarted by init. mcservice died once
more, and jmcs stayed attached to a dead mcservice: the phone re-enumerated but never got a session. A car-off later
killed and restarted mcservice again. Restarting jmcs by hand (`ctl.stop`/`ctl.start`) brought CarPlay and the
cluster map back at once.

Root cause, from the decompiled `MediaCoreService` and `libmedia_core_service_jni.so` (private research notes):
every broadcast to its listeners is `n = list.beginBroadcast(); for (...) item.onX(...); list.finishBroadcast();`
inside a `try` that catches `RemoteException` with no `finally`. If a listener dies or throws during the loop,
`finishBroadcast()` never runs and the list stays "in a broadcast". Every later `beginBroadcast()` throws
`IllegalStateException`: on a Java thread that kills mcservice (Dec 18: `onStrageEvent`, `onPositionUpdate`); on a
native callback thread the native code never checks for the exception, and Dalvik aborts at the next class lookup
(the `CurrentModes` and `AudioFormat` objects built in the modes and audio-format callbacks). After two deaths
Android stops restarting mcservice ("Service crashed 2 times, stopping"), which is the original "no device connected".

Fixes in v0.1.1:
- **Broadcast guard** (`BroadcastGuard.java`, Xposed, mcservice process only): before
  `MediaCoreService.mCallbackList.beginBroadcast()`, a broadcast left open is closed. mcservice uses that list only
  under one lock, so an open broadcast there is always a leaked one. Logs to logcat (`ClarityLink`) and to
  `files/claritylink_guard.log` in mcservice's data folder (logcat rotates in about two minutes on this unit because
  of CarPlay GPS lines).
- **Recovery watchdog** (`cl_watchdog.sh`, started per jmcs start): when mcservice gets a new pid that stays up
  15 s, it ends jmcs so init starts a fresh one; at most 8 times per 30 minutes (`cl_boot/watchdog.log`). Until
  v0.1.3 the limit was 3 per boot and ran out after a few drives, because car-off only suspends the unit.
- Helper scripts now start in their own session: init kills the jmcs process group when jmcs exits, which had
  ended the resource saver and the boot recorder mid-sleep (the Garmin stop never ran on that boot).

Verified on the car (2026-12-19): after a real restart, one jmcs start, CarPlay and the cluster map up, watchdog
armed. Killing mcservice by hand twice: the guard installed in the new mcservice ("broadcast guard installed"), and
both times the watchdog restarted jmcs and CarPlay came back without touching the phone. After the first test the new
jmcs also crashed once on its own in the factory `iap2_storage_detach` (media library sync, no hook frames) and init
restarted it; that crash is open. A real leaked broadcast has not been seen with the guard yet; drives will show it.

### "No device" with the phone plugged in (2026-12-24, fixed in v0.1.3)

The watchdog limit had run out the day before. mcservice was then replaced at four car-offs in a row (13:19, 13:25,
13:53, 14:11) and each time the log says "limit 3 reached this boot, leaving it". The kernel log kept across the
restart shows what followed. After the first three, a wireless adapter was detected on the port and dropped off again
about every 2 s for as long as the car was on (64, 141 and 229 times). After the fourth, a cabled iPhone was detected
once and stayed on the port for 34 s without jmcs switching it to CarPlay, until the unit was restarted. CarPlay then
worked on both screens. So a phone present on USB bus 3 with no CarPlay points to a stale jmcs; an empty bus 3 points
to the port, a cable or no phone (next section). No log so far shows mcservice
replaced more than three times within 30 minutes, so 8 leaves room and still stops a runaway loop.

## Crash while CarPlay connects: second music library (2026-12-24, v0.1.4)

Symptom: after a restart, "confirm your phone is connected" with the phone plugged in, on no screen. jmcs crashed 5 s
after the iPhone's port had switched to CarPlay mode. init started a new jmcs, but the iPhone stayed in CarPlay mode,
so the new jmcs had nothing to connect to for at least 87 s, until the port's power was cut for 2 s by hand.

Cause, read from the stock binary and six saved crash records. jmcs keeps one local music library per phone in a
structure `sc`. In all six records that library was already fully set up when the iPhone reported a local library
again. `iap2_scan_libraries_info` sets the new one up over the old, `mc_ios_dev_child_register` normally refuses it
because a default library is registered, and the error path calls `iap2_storage_detach(sc->handle)` instead of
`iap2_storage_detach(sc)`. The handle is a small number, 0x2009 for example, and reading offset 0xc8 from it faults
at 0x20d1. No ClarityLink code is in the crash. Not known: whether the iPhone lists two libraries at once or sends an
update, and whether the crash also happens without ClarityLink.

Fix: `src/native/iap2_fix.c`, applied when jmcs starts, before it has threads. A second local library is skipped while
one is attached, and the wrong call is removed; the caller's own `iap2_storage_detach(sc)` follows it, so other failures
are still cleaned up. `tests/test_iap2_fix.py` runs both functions from the stock binary in an emulator with the
functions around them replaced by stand-ins: unpatched it faults at the same instruction and address as on the car.

Recovery: `jmcs_wrapper.sh` flags a repeated jmcs start, and `cl_usbwake.sh` then power-cycles the port once if it stays
in CarPlay mode with no new connection. It shares the limit of 6 power-cycles per hour.

## Phone not detected after a long sleep (2026-12-21, v0.1.2)

Symptom: after the car sat off for about 30 minutes or overnight, the iPhone was not recognized as plugged in;
holding audio power to restart fixed it. Kernel logs of the failing boot show both wakes powering the USB hosts back
up with no iPhone ever enumerating on the port (USB bus 3), while a 2-minute and a 26-minute sleep the same day
re-enumerated it about 3 s after the wake. Restarting jmcs during car-off (the watchdog does this when mcservice is
replaced at car-off) was ruled out: it happened on a good wake too.

The port is powered by the factory driver `melco_pm` (port 1 is the iPhone port, the OTG port). Writing a request
name to `usb1_vbus_off_req` and then to `usb1_vbus_off_drop` cuts and restores its power; requests are counted by
name, so ours never cancels the factory's. Done by hand on the car with CarPlay running: power off, back 2 s later,
iPhone enumerated 1.7 s after that, CarPlay back on both screens. `cl_usbwake.sh` does this automatically after a wake
when, after 15 s (plus a 3 s confirmation), there is neither an iPhone on the port nor a CarPlay session (bus 3 gone
means the port is in device mode, i.e. CarPlay running). Limits: 2 per wake, 6 per hour, cold boots skipped, power
restored on exit and at start. Log: `cl_boot/usbwake.log`.

Also in v0.1.2: the listener-list guard runs in carplayapservice and the navigation service as well (same factory
bug, crashes on 2026-12-20); the hook loads into jmcs only; the cluster viewer send timeout is 2 s.

Stuck boot logo (seen once, 2026-12-21, after a restart): the factory early rear-camera program (`/sbin/earlyrvc`)
never got its hand-off from the factory camera app (`earlyrvc.camappstatus` stayed 0), so it kept running, Honda's
boot animation never exited, and the display window order stayed pinned (`winz_mode`), hiding every app behind the
logo or wallpaper. A good boot shows `camappstatus` 1 and earlyrvc stopped. Cleared by a restart. No ClarityLink code
takes part in that hand-off; the boot snapshot now records it in case it recurs.

## Wireless CarPlay adapters (2026-12-24)

Tested with a Twelve South AirFly Drive. CarPlay works on the center screen; the cluster has no map. An adapter
presents itself to the car as an iPhone and runs its own CarPlay session with the real phone. Its session with the car
never offers `updateSessionRequest`, which the hook requires before it advertises a second screen, so the hook leaves
the session stock: every adapter session in the log is a bare `accept port=5000`, while cable sessions go on to
`OVERRODE SETUP1`. A second screen would need support in the adapter's own firmware.

Adapters also start up slower than an iPhone. `cl_usbwake.sh` waits 60 s, not 15 s, when the last session was
single-screen.

After a power cut an adapter needs about 31 s to appear on USB. Until v0.1.4 the rescue waited 15 s when the last
session was a dual-screen cable one, so an adapter used next was cut twice, about 20 s apart. That is in the log for
three drives on 2026-12-25 and 12-26 (the user recalls using the adapter); nothing was on the port and no CarPlay
session came during 12 to 14 minutes each. The adapter had time to recover after the last cut, so another cause is
possible. From v0.1.4 a second cut comes no sooner than 60 s after the first.

## Five days on v0.1.3 (2026-12-24 to 12-29, one boot)

No new native crash records. Two cable drives of 25 minutes each on 2026-12-28 had CarPlay and the map throughout:
median 30 fps, 39,020 and 41,771 frames, module memory flat at about 45 MB, no decoder restart. The watchdog restarted
jmcs six times, always at car-off. Garmin was stopped after each of the five wakes.

## What loads the unit (2026-12-24, from saved captures and drive logs)

Percentages are of one CPU core; the unit has four.

- **Factory `phonecoordination`: 29-34 %, all the time.** It turns car data-bus messages into Java objects for Honda's
  phone-app link, whether or not that link is used, so its garbage collector ran about three times a second. Left
  alone on purpose: the same path passes on messages labelled SRS (airbag), battery and engine to other services.
- **CarPlay (`jmcs`) about 20 %, SurfaceFlinger 14 %, our cluster map 11-12 %, factory log writers 8 %.**
- **ClarityLink without a map:** one connection check every 2 s and two sleeping shell helpers.
- **Garmin:** the largest app in memory, about 52 MB. The resource saver now stops it after each wake.
- **Not explained:** two drives on 2026-12-23 averaged about 57 % and 83-90 % of the whole CPU. Both held 29-30 fps on
  the cluster. The logs have no per-process figures for either; `eval/bug_capture.sh` during a drive would.

## Open items

- Confirm the USB wake rescue on a real long-sleep wake (`cl_boot/usbwake.log`).
- Garbled cluster map after a viewer reconnect past a full GOP buffer: request a keyframe from the iPhone (jmcs has
  `AirPlayReceiverSessionSendCommand` and a `forceKeyFrame` command string; the stock `ForceKeyFrame` helper was not
  linked in).
- Stuck early-camera hand-off: watch the boot snapshot for `camappstatus` 0.

- Capture per-process CPU on a busy drive (`eval/bug_capture.sh`).
- Watch the guard log and watchdog log over drives (`eval/collect_bug_logs.sh` grabs both).
- Confirm on the car that the music library fix (v0.1.4) stops the `iap2_storage_detach` crash: the hook log then says
  "second music library from the phone skipped" and no new tombstone follows.
- Other factory jmcs crashes, not covered by that fix: one in `iap2_media_lib_update_free` (2026-12-24 14:27) and two
  `os_panic` in `iap2_scan_thread` (up to 2026-12-19). The v0.1.4 USB recovery should bring CarPlay back after them.
- An unexplained boot (Dec 19, 18:00) where jmcs started but no CarPlay session began; no crash records, logs lost.
- Long-drive soak with the map active: jmcs restarts, decoder errors, memory, heat.
- Real-map smoothness judged by eye while driving (turns, pans).
- Reconnects: cable unplug and replug, iPhone lock and sleep, calls during navigation, repeated Siri sessions.
- Recovery evidence on the car:
  - **Rehearsed:** module uninstall plus a power cycle.
  - **Not yet observed:** a real reboot returning jmcs to stock, `restore_stock.sh`, and the USB recovery stick.
- Behaviour when the cluster leaves the nav page for long periods while the stream continues.

## Known operating facts (this head unit)

- `adb reboot` boots with a blank center screen; power-cycle the car instead.
- A short car off and on is often only standby. A real reboot needs the car off and locked for about 10 minutes;
  check `/proc/uptime`. A new or updated module only loads on a real boot.

## Cluster map below 30 fps (2026-12-29)

From 2026-12-20 to 12-28 nearly every ten-minute period with the map had a median of 30.0 fps. On 2026-12-29 the drive averaged 19.0 fps
over 14 minutes (15,752 frames) and the map stayed at 16-22 fps when parked afterwards.

- **Not the turn card alone:** the rate had already fallen to 21-24 fps at 13:21, on the map-only view, before the card was
  loaded. On 2026-12-21, 16:50 to 16:52, the map-only view also dropped from 30 to 16 fps and returned to 30 by itself.
- **Not a busy head unit:** load was about 5 to 6 on the slow drive and 6 to 13 on drives that held 30 fps. Memory was steady.
- **No sign of frames lost here:** the module draws every live frame it receives, except during cameras and handovers,
  and the hook has logged no dropped viewer since 2026-12-20.
- **It moves between fixed levels** (about 16, 21, 27 and 30 fps) and holds them for minutes, also while parked.

- **Nothing waits in the car:** sampled live for about 20 s at 27.5 fps, the receive queue of the video connection was empty in 80 of
  80 samples, with the CPU 67 % idle. The larger 800x262 stream ran faster (27-28 fps) than the old one had an hour
  before at the same spot, so decoding is not the limit there.

So the iPhone most likely sends fewer frames, as it would when saving power or hot. The queue has not been sampled during a
16 fps period, and the reason on the phone is not known. Next: note Low Power Mode, battery level and phone temperature
on a slow drive, and compare with Low Power Mode off and a cool phone.
