# Roadmap

Type111 navigation on the cluster is demonstrated (2026-12-17). Priorities, in order:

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

Later build (after stability): **turn-by-turn instructions on the cluster** ("turn right in 500 ft"), not only the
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
