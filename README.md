# ClarityLink

ClarityLink is an independent research and Android integration project for the 2018 Honda Clarity PHEV. Its goal is to preserve factory Type110 Apple CarPlay on the center display while adding independent, iPhone-origin Type111 navigation video to the instrument cluster.

> **Project status — December 15, 2026:** Offline integration and display qualification are in progress. The latest published Civic comparison and Clarity display work is in [draft PR #215](https://github.com/bmreyes25/ClarityLink/pull/215), stacked on [PR #213](https://github.com/bmreyes25/ClarityLink/pull/213) and [PR #210](https://github.com/bmreyes25/ClarityLink/pull/210). These changes are not yet merged into main. Accepted development checkpoint: **0.0.1.16**. Genuine Type111 playback on the Clarity has not been demonstrated. No car-ready release is available.

ClarityLink is not affiliated with Honda, Mitsubishi Electric, or Apple.

## Special thanks & credits

A special thank you to [@carl0sra1n](https://github.com/carl0sra1n), creator of **[CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen)**, for sharing his dual-screen CarPlay implementation, answering our compatibility questions, and helping advance native cluster navigation research on Honda's MY16ADA platform. On December 15, 2026, he explicitly granted ClarityLink permission to reuse and adapt his work with attribution. His reported successful Civic implementation is an important reference for our Clarity research.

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

We appreciate the developers who have shared their work and offered feedback. References and inspiration do not imply that upstream code has been incorporated, that the authors endorse ClarityLink, or that their software is compatible with the Clarity. Upstream licenses, attribution notices and redistribution terms remain applicable. See [research references and provenance](docs/research/references/README.md) and the [Civic compatibility research on the development branch](https://github.com/bmreyes25/ClarityLink/blob/0e499210825d1f7543d949dce6f08b8f858ab781/docs/research/civicaltscreen-compatibility.md).

## Project goals

- Preserve the original factory receiver and center-display CarPlay experience.
- Establish an independent authorized secondary video stream and a reliable Android API 17 / ARMv7 media and display path.
- Retain factory audio, input controls, speedometer, power indicator, warnings and reverse-camera priority.
- Support safe withdrawal, resource cleanup and complete factory restoration.
- Explore expanded cluster navigation only after the initial navigation region and factory display priorities are qualified.

## Selected architecture

The intended design retains the original Honda JMCS receiver and the existing ClarityLink media engine. Secondary navigation is rendered through an independent Android display host, while Type110 remains on the center screen.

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
| Independent display engine | Project-owned synthetic media, renderer lifecycle and withdrawal tests have run in laboratory environments. Factory Display 1 ownership and presentation are not established. |
| Hardware capacity | An earlier limited NVIDIA decoder probe reported concurrent output at 15 FPS with factory CarPlay disconnected; this is not an integrated vehicle test. |
| Civic compatibility | Offline comparison and API 17 build work are documented in PR #215. The upstream developer reports working dual-screen playback on his Civic at revision 8b3c5ed; that is not proof of Clarity compatibility. |
| Realistic software-emulator media | Primary 800×480 decoding remains unqualified; the reported dual-stream test produced no primary output and partial secondary output. Do not equate this with Tegra hardware performance. |
| Recovery and installation | No qualified vehicle installation or complete restoration has been demonstrated. |

Earlier synthetic pipeline results are recorded in [PR #204](https://github.com/bmreyes25/ClarityLink/pull/204). A separate PlayPort receiver observed iPhone Type111 negotiation; it does not establish Honda JMCS session authority or genuine Clarity playback.

## Current blockers and roadmap

1. Establish an authorized, same-session secondary-media boundary while retaining factory Type110.
2. Resolve the outstanding decoder qualification gap and verify independent display presentation.
3. Establish the physical Clarity navigation aperture and factory display priority.
4. Qualify lifecycle behavior, resource usage and complete recovery.
5. Consider vehicle integration only after the required technical and vehicle-safety review, independent recovery evidence and explicit owner approval.
6. Evaluate expanded navigation layout after initial integration is demonstrated.

Follow [Issue #62](https://github.com/bmreyes25/ClarityLink/issues/62) and the [development board](https://github.com/users/bmreyes25/projects/2) for active work. The integration PRs contain newer evidence than the corresponding main-branch status documents until normal review and merge are complete.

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

The suite may also require Node.js for the visual simulator checks. Read [testing instructions](docs/development/testing.md) for the complete local setup. API 17 builds use the project's pinned Android SDK, JDK, and NDK; follow [development setup](docs/getting-started/development-setup.md) and [tool guidance](tools/README.md). Run emulator-only checks through the guarded project runners. Never use Honda ADB or run vehicle-facing commands as part of ordinary development.

Maintainer workspaces use the ClarityLink USB Studio environment so project files, toolchains, build products, and temporary outputs remain on the external project drive. Contributors should follow the tool paths documented for their own environment and avoid duplicating large toolchains.

## Collaboration

Contributions are useful in offline original-JMCS analysis, native/API 17 integration, provider-to-decoder lifecycle tests, standalone Presentation behavior, and evidence review. Please keep changes source-backed, synthetic where runtime proof is needed, and explicit about what each result does not prove. Do not submit vehicle modifications, authentication bypasses, third-party credentials, raw Honda captures, or firmware.

## Safety and licensing

`safeForHonda() == false`. No vehicle operation is authorized by this README or by offline research. Do not connect to Honda ADB, modify installed JMCS, alter firmware or boot configuration, interfere with factory displays or warnings, or change vehicle controls.

See the [vehicle-testing policy](docs/safety/vehicle-testing.md) for the complete boundary. No software license has been selected. Do not assume the repository grants permission to reuse its contents; see the [license decision](docs/project/license-decision.md).
