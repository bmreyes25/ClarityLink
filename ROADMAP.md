# Roadmap

Type111 navigation on the cluster is demonstrated (2026-12-17). Priorities, in order:

## Next round: performance and reliability

Each step is measured on the car before and after, and kept only if it helps.

1. **Reliable CarPlay start:** install v0.1.4, then several restarts and car-off/on cycles, including one long sleep.
2. **Baseline:** record per-process CPU, memory, heat and map frame rate on a normal drive (`eval/bug_capture.sh`).
   The very busy drives of 2026-12-23 are still unexplained, so this decides what to optimize.
3. **Garbled map:** ask the iPhone for a new keyframe when the cluster viewer reconnects.
4. **Lower our own load:** the map costs 11-12 % of one core; compare 30, 24 and 20 fps.
5. **Factory load:** log writers use about 8 % of one core. Study what depends on them before changing anything.
   `phonecoordination` (29-34 %) stays untouched while it carries airbag, battery and engine messages.
6. **Soak test:** a drive of 30 minutes or more with the map active, then close
   [#234](https://github.com/bmreyes25/ClarityLink/issues/234) if it stays clean.

7. **Turn-by-turn on the cluster:** Apple Maps' own turn card shows on the cluster (`gen_info_override.py
   --view map-card`, 2026-12-29, parked and on one drive; made smaller the same day). Next: check
   the smaller size while driving, and try `card` alone, which should need far less video.

## 1. Stability and reliability
- Long drives with the map active: jmcs restarts, decoder errors, heat. See [docs/STABILITY.md](docs/STABILITY.md).
- Reconnect behaviour: unplug and replug, iPhone sleep, phone calls, Siri sessions.
- Rehearse every recovery path on the car: real reboot, `restore_stock.sh`, the kill switch, the USB stick.

## 2. Factory feature compatibility
- Center-screen CarPlay with the map active: touch, audio, Siri, calls, steering-wheel controls, reverse camera.
- Warnings and popups over the map beyond Door Open (volume, other warning types).
- ~~Verify the CarPlay-Siri voice prompt suppression on the car.~~ Verified 2026-12-18 (3 of 3).

## 3. Expanded cluster navigation
- Calibrated, parked measurement of the visible cluster area before any size change.
- Correct the cluster's advertised physical size (currently derived from the center screen's width).
- See [docs/DISPLAY-EXPANSION.md](docs/DISPLAY-EXPANSION.md).

Turn-by-turn in the CarPlay cluster picture itself is the `--view` setting above. A different, later idea: **turn-by-turn instructions on the factory cluster page** ("turn right in 500 ft"), not only the
map. The stock jmcs predates Apple's iAP2 route-guidance messages (it only knows the turn-by-turn audio owner), so
this needs either new iAP2 route-guidance handling in the hook feeding the factory cluster's own turn-by-turn page, or
reading the maneuver from the map video. Noted 2026-12-19; see the route-guidance row in
[docs/CARPLAY-R15.md](docs/CARPLAY-R15.md).

Later CarPlay R15-era features (keyframe requests, night mode, view areas, route-guidance data) are surveyed in
[docs/CARPLAY-R15.md](docs/CARPLAY-R15.md).

## 4. Factory audio enhancements
- Listening and measurement baseline, factory settings, then physical upgrades; no head-unit audio software changes.
- See [docs/AUDIO-ENHANCEMENT.md](docs/AUDIO-ENHANCEMENT.md).

## 5. Performance
- Frame pacing of the live map; decoder resource use with two CarPlay streams.

## 6. Further infotainment modernization
- Candidates to be evaluated after 1–5.

## 7. Community release readiness
- Support beyond firmware 1.F1A2.45 (offset discovery is documented in [docs/COMPATIBILITY.md](docs/COMPATIBILITY.md)).
- Installation that does not require a development machine; release artefacts; boot persistence (now a boot
  launcher on the reference car) as a supported option once the recovery paths are proven.
