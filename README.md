# ClarityLink

Apple CarPlay navigation on the **instrument cluster** of the Honda Clarity, as a real second CarPlay screen
(Type111 "altScreen"), while factory center-screen CarPlay and the factory gauges keep working.

> **Milestone — December 17, 2026.** On a 2018 Clarity PHEV Touring (head unit MY16ADA, firmware `1.F1A2.45`), the
> iPhone negotiated a second CarPlay screen with the stock receiver and the **live Apple Maps view rendered on the
> instrument cluster**, hardware-decoded at up to 30 fps, with center-screen CarPlay and the cluster's speed, power and
> warning displays still in place.
>
> **Demonstrated, not qualified.** This works on one car. Reliability over long drives, every factory feature with
> the map active, recovery from every failure mode and other firmware versions are not yet verified. See
> [docs/VALIDATION.md](docs/VALIDATION.md) for exactly what has and has not been shown.

ClarityLink is a port of [carl0sra1n/CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen) (2016 Civic) to the
Clarity. **Big thanks to @carl0sra1n**; see [Credits](#credits).

## Honda Hack 8.0: cluster maps for more Hondas (announced 2026-12-31)

[Honda Hack](https://www.autohack.org/) 8.0 was [announced](https://x.com/TheHondaHack/status/2138847900721660178) with
wireless CarPlay on the factory head unit (no dongle) and CarPlay maps with turn directions in the instrument cluster.
It is a separate, paid product by another developer, not part of ClarityLink. If you have one of the other cars below,
look there first: ClarityLink only supports the 2018 Clarity firmware listed under [Requirements](#requirements).

Honda Hack's site lists these [supported vehicles](https://www.autohack.org/vehicles/):

| Vehicle | 8.0 wireless CarPlay and cluster maps |
|---|---|
| Civic 10th gen | Shown in the announcement |
| CR-V 5th gen, Accord 9th gen (2016 refresh, 2017 hybrid), Pilot 2016-2017, Ridgeline 2016-2018 | Not stated; check with Honda Hack |
| Clarity | **Parked test only:** both worked on our 2018 reference car (2027-01-01, 8.0.2), see below |

### Parked test on a 2018 Clarity (2027-01-01)

One car, one evening, parked, with ClarityLink removed first. **Not tested while driving.**

| Check | Result with Honda Hack 8.0.2 |
|---|---|
| Wireless CarPlay on the center screen | Worked, no dongle |
| Apple Maps on the instrument cluster | Worked for about a minute; the map stream stopped and restarted a few times while settings were being tried |
| Restart after installing | One restart, stuck on the wallpaper; turning the car fully off and on cleared it. The same fault was seen once before 8.0 |
| Driving, calls, Siri, automatic reconnect, CPU and memory use | Not tested |

- Wireless CarPlay is a separate paid add-on inside Honda Hack (US$18 per head unit on 2027-01-01; it needs Honda Hack Pro).
- The cluster stayed blank until Honda Hack's **custom meter** setting was turned on. The car model stayed on Clarity, and
  Honda Hack used its Civic cluster layout.
- The car leaves its normal Wi-Fi network while wireless CarPlay runs, because it uses its own hotspot for the iPhone.

**Do not install 8.0 over ClarityLink:** ClarityLink loads through Honda Hack, replaces how CarPlay starts and draws in the
same cluster area, so the two may conflict. Remove ClarityLink and restore the stock CarPlay program first
(`src/scripts/restore_stock.sh --remove-persistence --uninstall-module`). ClarityLink was built and tested with 7.7.7.

## What works today

| Area | Status (2026-12-24, one car, ClarityLink v0.1.3) |
|---|---|
| Second-screen negotiation with the stock receiver (`jmcs`) | Verified: SETUP `altScreen`, extended `/info`, stream 111 |
| Live decryption of the cluster stream with jmcs's own crypto | Verified: `frame0 … DECRYPT_OK` |
| Hardware decode on the cluster (Display 1) | Verified: 30 fps synthetic, 23–34 fps live map |
| Factory center-screen CarPlay with the map active | Verified across camera switches after the [#234](https://github.com/bmreyes25/ClarityLink/issues/234) fix |
| Rear and LaneWatch cameras with the map active | Verified: map freezes during cameras, 20 switches with no CarPlay crash (#234) |
| Door Open warning over the map, cluster page switching | Verified |
| Factory nav page restored when the stream ends | Verified |
| Factory voice-command prompt hidden during CarPlay Siri | Verified, 3 of 3 |
| Boot persistence (hook loads when jmcs starts at boot) | Verified: the hook loads at every boot. CarPlay start-up is not yet fully reliable, see "Still open" |
| Cluster map after a fresh boot | Verified in the car 2026-12-19: hook waited 26 s for the key, first frame decrypted, map shown |
| CarPlay after a factory media-service crash (v0.1.1) | Guard and recovery watchdog verified with two simulated crashes |
| Apple Maps turn card on the cluster (`--view map-card`, v0.1.4) | Shown on the car 2026-12-29, parked and on one drive; the smaller size has only been seen parked |
| Phone detected after a long sleep (v0.1.2) | Port power-cycle verified by hand on the car; automatic rescue awaiting a real long-sleep wake |

### Turn-by-turn on the cluster (new in v0.1.4)

Apple Maps now draws its own turn card on the cluster map, with the next maneuver and the street name. Screen captures
from the reference car on 2026-12-29, parked with a route running (street name covered and map blurred for
privacy):

| Before: map only | Now: map with turn card |
|---|---|
| ![Cluster map with the route and no directions](docs/images/cluster-map-only.png) | ![Cluster map with a turn card above the route](docs/images/cluster-turn-card.png) |

It is a setting in the file ClarityLink sends the iPhone, chosen with `gen_info_override.py --view`: `map-card` (map and
card, used on the car), `card` (card alone, not tried yet) or `map` (the default). iOS places the card at the top of the visible
area. The setting is stored on the head unit, so it stays across restarts. The card updated correctly on a first drive,
where it covered half the map, so it was made smaller: 282×70 px instead of 450×96, with the full street name. The
smaller size has not been checked while driving yet. Details:
[docs/DISPLAY-EXPANSION.md](docs/DISPLAY-EXPANSION.md#turn-card-2026-12-29).

## Project status (2026-12-29)

- **Installed on the reference car:** v0.1.4 with the v0.1.5 cluster layout, since 2026-12-29. CarPlay and the cluster map start at boot, and an
  off switch and undo scripts are in place.
- **New in v0.1.5:** a smaller turn card that shows the full street name.
- **Under investigation:** since 2026-12-29 the cluster map often runs at 16-22 fps instead of 30
  ([details](docs/STABILITY.md#cluster-map-below-30-fps-2026-12-29)).
- **New in v0.1.4:** a fix for the start-up crash listed under "Still open", and turn-by-turn directions on the
  cluster map. The first start-up on the car was clean; more restarts and drives are needed.
- **Current focus:** reliability first, then performance. The plan is in [ROADMAP.md](ROADMAP.md).
- **Not proven yet:** long drives with the map active, recovery from every failure, other cars or firmware versions.

### Bugs found and fixed

"Confirmed" means the fix was seen working on the car. Causes and evidence are in [docs/STABILITY.md](docs/STABILITY.md).

| Problem | Cause | Fix | Version | On the car |
|---|---|---|---|---|
| Center screen blank after 1-2 minutes, cameras stutter ([#234](https://github.com/bmreyes25/ClarityLink/issues/234)) | Map and factory video competing for the CPU and decoder | Map freezes during cameras and screen handovers; optional stop of the factory Garmin app | 0.1.0 | Confirmed over 20 camera switches; long-drive test pending |
| "No device connected" after a restart | Our old start-up step killed `jmcs` after the iPhone had connected | A launcher starts `jmcs` with the hook from the beginning of boot | 0.1.0 | Confirmed |
| No cluster map after a fresh boot | The hook gave up after 30 s waiting for the video key | It waits as long as the session lasts | 0.1.0 | Confirmed |
| CarPlay dead after the car sat off | Factory media service leaves a listener list stuck and crashes; `jmcs` stays attached to the dead copy | Guard closes the stuck list; watchdog restarts `jmcs` | 0.1.1 | Confirmed with two simulated crashes |
| Phone not detected after a long sleep | The phone's USB port comes back without seeing the phone | Port power is cut for 2 s and restored | 0.1.2 | Confirmed by hand; automatic rescue not yet seen after a real long sleep |
| CarPlay app and navigation service crashes | Same factory listener bug as above | Guard extended to both services | 0.1.2 | Installed; watching the logs |
| "No device" with the phone plugged in, after several drives | Watchdog limit counted per boot, but the unit sleeps for days without rebooting | Limit is now 8 restarts per 30 minutes | 0.1.3 | Confirmed: six restarts over five days without running out; CarPlay came up on both cable drives since |
| Wireless adapter interrupted while starting after a wake | USB rescue waited only 15 s | Waits 60 s after a single-screen session (0.1.3), and before any second power cut (0.1.4) | 0.1.4 | Not yet tested. 0.1.3 still cut twice when the adapter followed a cable session |
| Garmin back in memory on every drive after the first | It was stopped once per boot only | Stopped after every wake, unless on screen | 0.1.3 | Confirmed after five wakes |

### Still open

| Problem | What is known | Next step |
|---|---|---|
| CarPlay sometimes crashes while starting ("confirm your phone is connected") | Factory `jmcs` bug when the iPhone reports a second music library | v0.1.4 is on the car with one clean start so far; keep watching. Cutting the phone port's power brought CarPlay back once |
| Other factory `jmcs` crashes in the same iPhone-link code | Three on record, causes unknown | Collect more records; v0.1.4 adds automatic recovery |
| Cluster map stays garbled until CarPlay restarts | The viewer reconnects after the hook's video buffer has filled | Ask the iPhone for a new keyframe |
| Very busy CPU on some drives | Two drives on 2026-12-23 averaged about 57 % and 83-90 % | Record per-process CPU while driving |
| Wrong clock just after start-up | Possibly the navigation service crash guarded in v0.1.2 | Watch for it |
| Stuck boot logo (seen once) | Factory camera hand-off never finished; a restart cleared it | Watch the boot snapshots |
| No cluster map through a wireless adapter | The adapter tested never offers the car a second screen | Needs support in the adapter's firmware |

## How it works

The stock CarPlay receiver `jmcs` is started through a bind-mounted wrapper with a small `LD_PRELOAD` library
([src/native/hook.c](src/native/hook.c)). It tells the iPhone the car has a second screen, accepts the iPhone's
Type111 stream and decrypts it using jmcs's own functions. Decoded H.264 goes over a local socket to an Xposed module
([src/xposed](src/xposed)) inside the factory cluster app, which shows it on the cluster's navigation page with the
Tegra hardware decoder. Without boot persistence nothing on `/system` changes and a reboot returns everything to
stock. With it, `/system/bin/jmcs` becomes a small launcher (the stock binary stays beside it as `jmcs.stock`) that
starts jmcs with the hook at every boot; an off switch and an undo script return it to stock.
Details: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Requirements

- 2018 Honda Clarity with head unit MY16ADA, firmware **1.F1A2.45**. Every script and the hook check the firmware and
  the stock `jmcs` SHA-256 first; on anything else the hook stays passive.
- Root on the head unit, adb over Wi-Fi, and Honda Hack 7.7.7 (its Xposed bridge loads the module; ClarityLink is untested with 8.0).
- To build: Android SDK (build-tools, `platforms;android-17`), NDK r23c, JDK 17, Python 3; ffmpeg with libx264 for the
  rendering test.

## Quick start

1. Read [docs/VALIDATION.md](docs/VALIDATION.md) and [SECURITY.md](SECURITY.md).
2. Build and run the offline checks: `bash tests/run_all.sh`.
3. Install in stages, parked, following [docs/INSTALL.md](docs/INSTALL.md). Every stage is reversible. Until Stage 3
   (boot persistence) the hook lives in memory only.

Do not use `adb reboot` on this head unit (it boots with a blank center screen); power-cycle the car instead.

## Repository layout

```
src/native/     LD_PRELOAD hook for jmcs (Type111 negotiation and decryption)
src/xposed/     Xposed module for the factory cluster app (decoder and display)
src/scripts/    deploy, enable, restore, boot persistence, on-unit launcher and recorders, configuration
src/recovery/   USB-stick recovery script (via Honda Hack's recovery hook)
eval/           rendering test with synthetic H.264 (no jmcs or CarPlay needed)
tests/          offline checks; firmware-specific ones run when you point them at your own files
docs/           install, architecture, compatibility, validation, stability, roadmap topics
```

## Direction

The original goal (Type111 navigation on the cluster) is demonstrated. Work now focuses on, in order: stability and
reliability, factory feature compatibility, expanded cluster navigation, factory audio enhancements, performance,
further infotainment modernization, and readiness for a community release. See [ROADMAP.md](ROADMAP.md).

## Safety

ClarityLink modifies how the head unit behaves. Test parked, keep the recovery options ready, and stop at the first
sign that a factory function (warnings, camera, calls, controls) behaves differently. The authors accept no
liability. ClarityLink is not affiliated with or endorsed by Honda, Mitsubishi Electric or Apple; product names are
used only to identify compatibility.

## Credits

**[@carl0sra1n](https://github.com/carl0sra1n) — [CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen).**
ClarityLink's hook, module and scripts are adapted from CivicAltScreen, and its author answered our compatibility
questions and gave permission to reuse and adapt the work with credit
([discussion](https://github.com/carl0sra1n/CivicAltScreen/issues/1)). See [NOTICE](NOTICE).

Thanks also to [@alexpotv](https://github.com/alexpotv) and the authors of these projects for research and inspiration
(no code from them is included):

| Project | Contribution to our research |
|---|---|
| [Clusters](https://github.com/alexpotv/Clusters) | Honda secondary-display presentation and cluster UI research |
| [openpilot](https://github.com/commaai/openpilot) and [@trung791997's Honda head-unit branch](https://github.com/trung791997/openpilot/tree/honda-hu-dash-map) | Comparative cluster map rendering |
| [CarPlay-CRV](https://github.com/lylechencm-xh/CarPlay-CRV), [DiPlay](https://github.com/shihabal3amri/DiPlay), [DiPlay-GeeLy](https://github.com/tianwenbro/DiPlay-GeeLy), [ic1101](https://github.com/librick/ic1101) | Android media, display lifecycle and automotive display comparisons |
| MHI2Q-CarPlay-AltScreen, MHI2Q CarPlay, MHI2 AltScreen, MH2P Cluster | Multi-display CarPlay on other platforms |
| xcertplay, [LIVI](https://github.com/f-io/LIVI), [OCBM](https://github.com/lvalen91/ocbm) | CarPlay receiver and adapter research |
| [Ghidra](https://github.com/NationalSecurityAgency/ghidra), [REA](https://github.com/morluto/rea), 0xMovez | Analysis tooling and methodology |

## License

Independently written ClarityLink code and documentation: [MIT](LICENSE). Files adapted from CivicAltScreen are
distributed under its author's permission and are **not** relicensed under MIT; [NOTICE](NOTICE) lists them.

## History

The research phase (simulators, lab pipelines, receiver prototypes, step reports) is preserved at the git tag
[`research-archive-2026-12-17`](https://github.com/bmreyes25/ClarityLink/tree/research-archive-2026-12-17).
