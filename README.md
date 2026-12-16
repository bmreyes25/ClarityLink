# ClarityLink

ClarityLink is an independent Android integration project for the 2018 Honda Clarity PHEV. Phase 1 aims to show native Apple Maps and Google Maps in the cluster's existing navigation region while factory Type110 CarPlay, audio, controls, gauges, and warnings remain on their normal factory paths. ClarityLink is adding secondary-display support the original receiver does not provide.

> **Project status — December 15, 2026:** Repository consolidation [issue #217](https://github.com/bmreyes25/ClarityLink/issues/217) is complete through merged [PR #218](https://github.com/bmreyes25/ClarityLink/pull/218); the hardware-first roadmap is in merged [PR #220](https://github.com/bmreyes25/ClarityLink/pull/220). Navigation-only API 17 / ARMv7 work remains active in [issue #219](https://github.com/bmreyes25/ClarityLink/issues/219). Open [PR #223](https://github.com/bmreyes25/ClarityLink/pull/223) is the geometry/build baseline. Stacked [PR #224](https://github.com/bmreyes25/ClarityLink/pull/224) adds the independent navigation activity, presentation adapter and bounded H.264 startup gate as a disabled standalone candidate. Its generated-fixture gate tests and offline regression pass, and an API 17 DEX-only APK builds with no permissions or simulator/music sources. This qualifies source and package behavior only: MediaCodec output, NVIDIA performance, physical display presentation, genuine Type111 input and factory recovery remain unqualified. Generic simulator development, QEMU and repeated emulator decoder experiments are out of the Type111 critical path; existing code and evidence remain available for historical regression. PR #215 was closed as non-mergeable; its public branch and history remain preserved for audit and have not been purged. No vehicle-ready release is available.

ClarityLink is not affiliated with Honda, Mitsubishi Electric, or Apple.

## Credits

A special thank you to [@carl0sra1n](https://github.com/carl0sra1n), creator of **[CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen)**, for demonstrating dual-screen CarPlay on his Civic and answering our compatibility questions. His public [compatibility discussion](https://github.com/carl0sra1n/CivicAltScreen/issues/1) grants reuse and adaptation with attribution. The upstream repository has no declared license; ClarityLink will confirm public redistribution terms before importing source code.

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
- Build a navigation-only API 17 / ARMv7 app on the existing ClarityLink media and display engine. The authorized Type111 media source remains an unresolved integration boundary.
- Retain factory audio, input controls, speedometer, power indicator, warnings and reverse-camera priority.
- Support safe withdrawal, resource cleanup and complete factory restoration.
- Defer expanded cluster navigation until Phase 1 works reliably. Music overlays, custom music menus, and popup suppression are out of scope.

## Selected architecture

The intended design retains the original Honda JMCS and factory Type110 path while ClarityLink adds a separate navigation display/render path using the existing media engine. A supported source of authorized iPhone-origin Type111 media and a supported Clarity display handoff remain unverified; the design does not assume the receiver already implements Type111 for this display.

```mermaid
flowchart LR
  phone[iPhone] --> jmcs[Original Honda receiver]
  jmcs -->|Factory Type110| center[Center display]
  jmcs -.->|Authorized secondary media boundary unverified| provider[ClarityLink media provider]
  fixtures[Synthetic lab fixtures] --> provider
  provider --> codec[MediaCodec]
  codec --> host[Independent Android display host]
  host -.->|Physical presentation unverified| cluster[Instrument cluster]
```

The laboratory pipeline is not a demonstration of a production receiver integration or physical cluster scanout.

## Engineering progress

| Area | Evidence and limits |
|---|---|
| Factory platform | Offline research identifies Android 4.2.2/API 17, ARMv7 and NVIDIA Tegra, with two logical 800×480 displays. Physical cluster aperture and speedometer composition are unresolved. |
| Independent display engine | A standalone API 17 candidate uses the shared Surface MediaCodec decoder, configurable Civic-derived geometry and a Presentation/SurfaceView adapter. The activity and app are disabled by default, have no permissions, and contain no music or lab fixture sources. Generated H.264 startup-gate tests pass; actual MediaCodec output and factory Display 1 ownership are not established. |
| Hardware capacity | An earlier limited NVIDIA decoder probe reported concurrent output at 15 FPS with factory CarPlay disconnected; this is not an integrated vehicle test. |
| Civic compatibility | The developer reports working dual-screen playback on his Civic at revision 8b3c5ed. PR #215 was closed as non-mergeable because it contains receiver interception and privileged deployment material; its branch is not a Clarity compatibility result. |
| Software-emulator media | Earlier primary/dual-stream failures are retained as historical environment results. They do not represent Tegra behavior and do not gate Type111 integration. |
| Recovery and installation | No qualified vehicle installation or complete restoration has been demonstrated. |

Earlier synthetic pipeline results are recorded in [PR #204](https://github.com/bmreyes25/ClarityLink/pull/204). A separate PlayPort receiver observed iPhone Type111 negotiation; it does not establish Honda JMCS session authority or genuine Clarity playback.

## Current blockers and roadmap

1. Establish an authorized, same-session secondary-media boundary while retaining factory Type110.
2. Resolve the outstanding decoder qualification gap and verify independent display presentation.
3. Establish the physical Clarity navigation aperture and factory display priority.
4. Qualify lifecycle behavior, resource usage and complete recovery.
5. Consider vehicle integration only after the required technical and vehicle-safety review, independent recovery evidence and explicit owner approval.
6. Evaluate expanded navigation layout after initial integration is demonstrated.

Follow [Issue #217](https://github.com/bmreyes25/ClarityLink/issues/217), [current status](docs/status/current.md), [blockers](docs/status/blockers.md), and the [next action](docs/status/next-action.md). The existing [master roadmap](docs/roadmap/claritylink-master-plan.md) is the sole active roadmap; older campaign material in it is labeled historical.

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

The suite may also require Node.js for existing fast offline regression checks, including simulator tests retained from earlier work. These tests are regression support only; simulator and emulator qualification are not prerequisites for Type111 integration. The standalone navigation candidate uses tools/build_cl_t111_nav_app.sh; generated H.264 queue tests run through tools/test_cl_t111_nav_app.sh. Read [testing instructions](docs/development/testing.md) for the local setup. API 17 builds use the project's pinned Android SDK, JDK, and NDK; follow [development setup](docs/getting-started/development-setup.md) and [tool guidance](tools/README.md). Never use Honda ADB or run vehicle-facing commands as part of ordinary development.

Maintainer workspaces use the ClarityLink USB Studio environment so project files, toolchains, build products, and temporary outputs remain on the external project drive. Contributors should follow the tool paths documented for their own environment and avoid duplicating large toolchains.

## Collaboration

Contributions are useful in offline original-JMCS analysis, native/API 17 integration, provider-to-decoder lifecycle tests, standalone Presentation behavior, and evidence review. Please keep changes source-backed, synthetic where runtime proof is needed, and explicit about what each result does not prove. Do not submit vehicle modifications, authentication bypasses, third-party credentials, raw Honda captures, or firmware.

## Safety and licensing

`safeForHonda() == false`. No vehicle operation is authorized by this README or by offline research. Do not connect to Honda ADB, modify installed JMCS, alter firmware or boot configuration, interfere with factory displays or warnings, or change vehicle controls.

See the [vehicle-testing policy](docs/safety/vehicle-testing.md) for the complete boundary. No software license has been selected. Do not assume the repository grants permission to reuse its contents; see the [license decision](docs/project/license-decision.md).
