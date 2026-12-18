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

## What works today

| Area | Status (2026-12-17, one car) |
|---|---|
| Second-screen negotiation with the stock receiver (`jmcs`) | Verified: SETUP `altScreen`, extended `/info`, stream 111 |
| Live decryption of the cluster stream with jmcs's own crypto | Verified: `frame0 … DECRYPT_OK` |
| Hardware decode on the cluster (Display 1) | Verified: 30 fps synthetic, 23–34 fps live map |
| Factory center-screen CarPlay during the session | Verified in capture mode; full check with the map active pending |
| Door Open warning over the map, cluster page switching | Verified |
| Factory nav page restored when the stream ends | Verified |
| Factory voice-command prompt hidden during CarPlay Siri | Implemented, not yet verified on the car |

## How it works

The stock CarPlay receiver `jmcs` is started through a bind-mounted wrapper with a small `LD_PRELOAD` library
([src/native/hook.c](src/native/hook.c)). It tells the iPhone the car has a second screen, accepts the iPhone's
Type111 stream and decrypts it using jmcs's own functions. Decoded H.264 goes over a local socket to an Xposed module
([src/xposed](src/xposed)) inside the factory cluster app, which shows it on the cluster's navigation page with the
Tegra hardware decoder. Nothing on `/system` is modified; a reboot returns everything to stock.
Details: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Requirements

- 2018 Honda Clarity with head unit MY16ADA, firmware **1.F1A2.45**. Every script and the hook check the firmware and
  the stock `jmcs` SHA-256 first; on anything else the hook stays passive.
- Root on the head unit, adb over Wi-Fi, and Honda Hack (its Xposed bridge loads the module).
- To build: Android SDK (build-tools, `platforms;android-17`), NDK r23c, JDK 17, Python 3; ffmpeg with libx264 for the
  rendering test.

## Quick start

1. Read [docs/VALIDATION.md](docs/VALIDATION.md) and [SECURITY.md](SECURITY.md).
2. Build and run the offline checks: `bash tests/run_all.sh`.
3. Install in stages, parked, following [docs/INSTALL.md](docs/INSTALL.md). Every stage is reversible; the hook lives
   in memory only.

Do not use `adb reboot` on this head unit (it boots with a blank center screen); power-cycle the car instead.

## Repository layout

```
src/native/     LD_PRELOAD hook for jmcs (Type111 negotiation and decryption)
src/xposed/     Xposed module for the factory cluster app (decoder and display)
src/scripts/    deploy, enable, restore, /info generator, configuration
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
