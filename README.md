# ClarityLink

ClarityLink is an independent, community-driven infotainment enhancement project for the Honda Clarity. Its original Type111 navigation objective has been demonstrated experimentally on one 2018 Honda Clarity PHEV Touring. The work is now focused on stability, compatibility, recovery, and a safe, supportable release.

> **Project status — December 17, 2026:** Owner-held evidence records a genuine Apple Maps Type111 view on the instrument cluster while factory center-screen CarPlay and factory gauges remained present. This is a single-vehicle feasibility milestone, not a production release or a claim of broad compatibility. The private experimental port and its installation material are not included in this repository; see the [milestone record](docs/status/milestone-2026-12-17.md) for evidence scope and remaining validation. Public ClarityLink app work remains active in [issue #219](https://github.com/bmreyes25/ClarityLink/issues/219) and [PRs #223–#225](https://github.com/bmreyes25/ClarityLink/pulls). Consolidation [issue #217](https://github.com/bmreyes25/ClarityLink/issues/217) is complete. PR #215 remains closed and its public branch/history is preserved; no history was rewritten. `safeForHonda() == false`; no vehicle-ready release is available.

ClarityLink is not affiliated with Honda, Mitsubishi Electric, or Apple.

## Credits

A special thank you to [@carl0sra1n](https://github.com/carl0sra1n), creator of **[CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen)**. CivicAltScreen provided the foundational implementation for the private Honda Clarity adaptation, and its author answered compatibility questions. The author's public [compatibility discussion](https://github.com/carl0sra1n/CivicAltScreen/issues/1) permits reuse and adaptation with attribution. The upstream repository declares no license, and public redistribution terms remain unresolved; the derivative source is therefore not included here.

Thank you also to [@alexpotv](https://github.com/alexpotv) and the authors and contributors of the following projects for their work and inspiration:

| Project | Contribution to our research |
|---|---|
| [Clusters](https://github.com/alexpotv/Clusters) | Honda secondary-display presentation and cluster UI research |
| [openpilot](https://github.com/commaai/openpilot) and [@trung791997's Honda head-unit branch](https://github.com/trung791997/openpilot/tree/honda-hu-dash-map) | Comparative cluster map rendering and graphics performance |
| [CarPlay-CRV](https://github.com/lylechencm-xh/CarPlay-CRV) and [DiPlay](https://github.com/shihabal3amri/DiPlay) | Android media and display lifecycle comparisons |
| [DiPlay-GeeLy](https://github.com/tianwenbro/DiPlay-GeeLy) and [ic1101](https://github.com/librick/ic1101) | Comparative automotive display research |
| MHI2Q-CarPlay-AltScreen, MHI2Q CarPlay, MHI2 AltScreen and MH2P Cluster | Comparative multi-display architecture on other automotive platforms |
| xcertplay, [LIVI](https://github.com/f-io/LIVI) and [OCBM](https://github.com/lvalen91/ocbm) | Comparative CarPlay receiver and adapter research |
| [REA](https://github.com/morluto/rea), 0xMovez and [Ghidra](https://github.com/NationalSecurityAgency/ghidra) | Research methodology and analysis tooling |

We appreciate the developers who have shared their work and offered feedback. References and inspiration do not imply that upstream code has been incorporated, that the authors endorse ClarityLink, or that their software is compatible with the Clarity. See [research references and provenance](docs/research/references/README.md) and the [consolidation report](docs/status/consolidation-reset.md).

## Project goals

- Preserve the original factory receiver and center-display CarPlay experience.
- Continue the public navigation-only API 17 / ARMv7 app on the existing ClarityLink media and display engine. The private on-car demonstration does not establish a supported and redistributable Type111 integration boundary in this repository.
- Retain factory audio, input controls, speedometer, power indicator, warnings and reverse-camera priority.
- Support safe withdrawal, resource cleanup and complete factory restoration.
- Defer expanded cluster navigation until Phase 1.1 stability and factory-compatibility checks are complete. Music overlays, custom music menus, and popup suppression are out of scope.

## Selected architecture

The public ClarityLink design retains the original Honda JMCS and factory Type110 path while adding a separate navigation display/render path using the existing media engine. A private experimental port has demonstrated genuine Type111 presentation on one Clarity, but it is not incorporated here. A supported, redistributable Type111 handoff and display contract for the public ClarityLink application remain unverified.

```mermaid
flowchart LR
  phone[iPhone] --> jmcs[Original Honda receiver]
  jmcs -->|Factory Type110| center[Center display]
  jmcs -.->|Public supported media boundary unverified| provider[ClarityLink media provider]
  fixtures[Synthetic lab fixtures] --> provider
  provider --> codec[MediaCodec]
  codec --> host[Independent Android display host]
  host -.->|Public app presentation unqualified| cluster[Instrument cluster]
```

The diagram describes the public ClarityLink application path; its receiver integration and physical presentation remain unqualified. The separate private Type111 feasibility result is summarized in the [milestone record](docs/status/milestone-2026-12-17.md).

## Engineering progress

| Area | Evidence and limits |
|---|---|
| Factory platform | The tested unit is a 2018 Honda Clarity PHEV Touring, MY16ADA / Andromeda, firmware 1.F1A2.45, Android 4.2.2/API 17, ARMv7, NVIDIA Tegra 3. This is one tested vehicle and firmware only. |
| Genuine Type111 on the Clarity | Owner-held evidence records a real Apple Maps Type111 view on the physical cluster on December 17, 2026, with factory Type110 and gauges present. The result is limited to one unit; there is no independent review, complete feature-coexistence matrix, long-duration result, or public release artifact. |
| Independent display engine | Project-owned synthetic media, renderer lifecycle and withdrawal tests have run in laboratory environments. Factory Display 1 ownership and presentation are not established. |
| Hardware capacity | An earlier limited NVIDIA decoder probe reported concurrent output at 15 FPS with factory CarPlay disconnected; this is not an integrated vehicle test. |
| Civic compatibility | The developer reports working dual-screen playback on his Civic at revision 8b3c5ed. PR #215 was closed as non-mergeable because it contains receiver interception and privileged deployment material; its branch is not a Clarity compatibility result. |
| Software-emulator media | Earlier primary/dual-stream failures are retained as historical environment results. They do not represent Tegra behavior and do not gate Type111 integration. |
| Recovery and installation | No qualified vehicle installation or complete restoration has been demonstrated. |

Earlier synthetic pipeline results are recorded in [PR #204](https://github.com/bmreyes25/ClarityLink/pull/204). A separate PlayPort receiver observed iPhone Type111 negotiation; it does not establish Honda receiver authority. The Clarity result is summarized separately in the [December 17 milestone record](docs/status/milestone-2026-12-17.md).

## Current priorities and roadmap

1. Validate factory center-screen CarPlay input, audio, Siri, calls, touch, controls, reverse camera, and warning visibility alongside the cluster map.
2. Measure stability, rendering smoothness, resource use, temperature, and long-duration behavior.
3. Verify startup, withdrawal, restoration, and recovery behavior without relying on boot persistence.
4. Resolve upstream redistribution terms and complete independent security and safety review before considering any source release.
5. Expand the navigation region only after the current layout is stable; assess factory audio and other infotainment changes separately.

The public ClarityLink application and the private experimental port are distinct workstreams. Existing API 17 tests and simulator results do not establish the private port's vehicle behavior. No vehicle operation is authorized by this README.

Follow [Issue #217](https://github.com/bmreyes25/ClarityLink/issues/217), [current status](docs/status/current.md), [blockers](docs/status/blockers.md), and the [next action](docs/status/next-action.md). The existing [master roadmap](docs/roadmap/claritylink-master-plan.md) is the sole active roadmap; older campaign material in it is labeled historical.

## Supported platform

The only reported physical demonstration used a 2018 Honda Clarity PHEV Touring with MY16ADA / Andromeda, firmware 1.F1A2.45, Android 4.2.2/API 17, ARMv7, and NVIDIA Tegra 3. Other years, trims, receiver revisions, and firmware versions are untested and unsupported.

## Repository guide

| Area | Contents |
|---|---|
| `src/` and `native/` | Negotiation models, existing receiver/provider engine, and native/JNI code |
| `android/` | API 17 receiver, decoder, TextureView, Presentation, and laboratory adapters |
| `tests/` | Offline, native, and Android contract/regression coverage |
| `tools/` | Build, verification, safety, and repository-maintenance tools |
| `docs/` | Current status, architecture, development setup, testing, and safety rules |
| `research/` and `step-reports/` | Dated research and campaign evidence; read each scope and limit before relying on a result |

Start with [current status](docs/status/current.md), [active blockers](docs/status/blockers.md), [integration readiness](docs/status/integration-readiness.md), and [development setup](docs/getting-started/development-setup.md).

## Development and testing

For the configured offline regression suite:

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-test.txt
PYTHON=.venv/bin/python ./tools/run_tests.sh
```

The suite may also require Node.js for existing fast offline regression checks, including simulator tests retained from earlier work. These tests are regression support only; simulator and emulator qualification are not prerequisites for Type111 integration. Read [testing instructions](docs/development/testing.md) for the local setup. API 17 builds use the project's pinned Android SDK, JDK, and NDK; follow [development setup](docs/getting-started/development-setup.md) and [tool guidance](tools/README.md). Never use Honda ADB or run vehicle-facing commands as part of ordinary development.

Maintainer workspaces use the ClarityLink USB Studio environment so project files, toolchains, build products, and temporary outputs remain on the external project drive. Contributors should follow the tool paths documented for their own environment and avoid duplicating large toolchains.

## Collaboration

Contributions are useful in offline original-JMCS analysis, native/API 17 integration, provider-to-decoder lifecycle tests, standalone Presentation behavior, and evidence review. Please keep changes source-backed, synthetic where runtime proof is needed, and explicit about what each result does not prove. Do not submit vehicle modifications, authentication bypasses, third-party credentials, raw Honda captures, or firmware.

## Safety and licensing

`safeForHonda() == false`. No vehicle operation is authorized by this README or by offline research. Do not connect to Honda ADB, modify installed JMCS, alter firmware or boot configuration, interfere with factory displays or warnings, or change vehicle controls.

See the [vehicle-testing policy](docs/safety/vehicle-testing.md) for the complete boundary. No software license has been selected. Do not assume the repository grants permission to reuse its contents; see the [license decision](docs/project/license-decision.md).
