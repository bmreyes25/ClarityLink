# ClarityLink

ClarityLink is an independent research and Android integration project for a 2018 Honda Clarity. Its goal is to keep factory Type110 CarPlay on the center display while routing a legitimate, independent Type111 navigation video stream through the original Honda JMCS receiver to the instrument cluster.

> **Current state:** Canonical main is 37c43aff9af8dc6c687aff17758774eb1e33bbd2. PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) is the published integration candidate and awaits independent review. Its live head and checks are shown on the PR; its changes are not in main until the normal merge. The synthetic media pipeline is demonstrated; genuine Honda Type111 playback and standalone Display 1 ownership are not.

ClarityLink is not affiliated with Honda or Apple.

## Special Thanks & Credits

A special thank you to [@carl0sra1n](https://github.com/carl0sra1n), creator of [CivicAltScreen](https://github.com/carl0sra1n/CivicAltScreen), for pioneering dual-screen Apple CarPlay on the Honda MY16ADA platform, sharing his research and implementation, and granting permission to reuse and adapt his work for ClarityLink.

His contributions, technical insights, and willingness to collaborate have significantly accelerated our research toward bringing native dual-screen CarPlay to the Honda Clarity.

ClarityLink is an independent project that aims to build upon this research and expand compatibility, reliability, and functionality for the Honda Clarity.

On December 15, 2026, carl0sra1n granted ClarityLink explicit permission to reuse and adapt CivicAltScreen source code. This permission covers reuse and adaptation; public redistribution terms remain separate.

⸻

## Selected architecture

The target path is:

**iPhone → modernized original Honda JMCS → legitimate independent Type111 video → existing ClarityLink media provider → ReceiverGeneration → JNI → NVIDIA MediaCodec → TextureView → Clusters-inspired independent Android display window → Honda Display 1 → instrument cluster.**

Factory Type110 CarPlay remains on the center display. ClarityLink does not replace JMCS, build a replacement cluster, or add a second media engine.

```mermaid
flowchart LR
  phone[iPhone] --> jmcs[Original Honda JMCS]
  jmcs -->|Factory Type110 stays on center display| center[Center display]
  jmcs -.->|Authorized Type111 admission and media handoff not established| provider[Existing ClarityLink media provider]
  subgraph Lab[Campaign 47 synthetic API 17 lab candidate in PR 204]
    fixtures[Synthetic Type110 and Type111 fixtures] --> provider
    provider --> generation[ReceiverGeneration]
    generation --> jni[JNI]
    jni --> codec[NVIDIA MediaCodec]
    codec --> texture[TextureView]
  end
  texture -.->|Project-owned lab host integrated| displayHost[Clusters-inspired Android window]
  displayHost -.->|Honda Display 1 ownership and restoration not established| display1[Display 1]
  display1 --> cluster[Instrument cluster]
```

The provider-through-TextureView lab path has been exercised with synthetic fixtures. Campaign 47 used Android Presentation as a laboratory host; Presentation is not a required final display architecture. PR #213 integrates the Clusters-inspired `IndependentDisplayWindowHost` in the project-owned lab path. Honda Display 1 admission, factory composition ownership, warning priority, and physical output remain unverified. TextureView readback does not prove display composition or physical scanout.

## Engineering progress

### Original JMCS and native work

The open development stack records offline analysis of the original JMCS binary, a stock-pass-through modification prototype, API 17/ARMv7 native loading, and an offline callback-to-test-extension demonstration. Main also contains a synthetic native Type111 transaction/receiver prototype and a bounded host-memory raster/lifecycle prototype. Its `/info` augmentation is disabled for zero-initialized profiles and accepts only an explicit synthetic policy. These results help define possible integration boundaries; they do not establish a production extension ABI, genuine session authority, installed modification, or Honda Type111 behavior.

### Campaign 47: synthetic media through the existing engine

PR #204 records a synthetic API 17 pipeline through the persistent provider and ReceiverGeneration, JNI, MediaCodec, and a Presentation-hosted TextureView. Its reported run exercised concurrent Type110 and Type111 fixtures, a 60-second dual-stream soak, secondary withdrawal, stale-frame rejection, Type110 continuity, and cleanup.

The run confirmed fixture content in the TextureView. It did not establish genuine iPhone media, Honda Display 1 admission, WindowManager composition, or physical panel output.

### Campaign 48: safer Type111 withdrawal

PR #204 removes a fallback that could disconnect the whole receiver when Type111-only cleanup could not be confirmed. A native regression verifies that a stale Type111 withdrawal cannot retire a newer stream or interrupt Type110. The intermittent runtime trigger remains unknown, and the added Android failure-path assertion has not run. The correction is not presented as a proven fix to that trigger.

### Separate receiver and Honda evidence

A genuine iPhone Type111 negotiation was observed with a separate PlayPort receiver. That result is useful topology evidence; it is not a ClarityLink receiver session, Honda JMCS authority, or a production credential.

Historical Honda observations and offline artifact analysis exist in the project records, but none demonstrates genuine Type111 playback on Honda or an independent video stream on Display 1. This repository-maintenance work performed no vehicle operation.

## Current blockers and roadmap

The main blockers are a supported original-JMCS secondary-display path, legitimate same-session Type111 media delivery, and an authorized standalone Display 1 ownership and restoration contract. Campaign 48 also needs a targeted API 17 failure-path run with event ordering and resource counts.

Campaign 64's receiver-owned display state and advertisement lifecycle are reused by Campaigns 66–69. Campaign 67 executed the producer through the built API17 ARMv7 companion in the Android 4.2.2 ARM emulator. Campaign 69 adds geometry-derived physical dimensions and one ViewArea/SafeArea to the existing lab descriptor builder, with host CoreFoundation sanitizer checks and API17/ARM synthetic-callback execution. The 80,40,640,400 presentation aperture is preserved in the nested SafeArea, and primary ownership, capability withdrawal, stale-generation rejection, and cleanup remain covered. This is new project-authored protocol-informed functionality, not Honda production compatibility or a JMCS call site. Honda need not have preexisting Type111 constructor code for us to author the candidate; production acceptance still requires legitimate same-session integration and receiver-generated advertisement. The latest accepted checkpoint remains **0.0.1.16**. Genuine receiver-generated advertisement with original Type110 preserved remains the v0.0.1.x acceptance gate. See the [Campaign 69 report](step-reports/CL-T111-ACTIVE-RECEIVER-ENGINEERING-69.md), [Campaign 67 runtime report](step-reports/CL-T111-NATIVE-PRODUCER-RUNTIME-67.md), and [master roadmap](docs/roadmap/claritylink-master-plan.md).

1. Establish the missing original-JMCS secondary-display functionality offline while proving stock Type110 stays unchanged.
2. Establish legitimate independent Type111 media delivery tied to the authenticated JMCS session.
3. Connect genuine authorized video through the existing ClarityLink media engine.
4. Establish standalone Mitsubishi Display 1 ownership, warning priority, withdrawal, and restoration.
5. Consider physical integration only after technical review, qualified vehicle-safety review, exact owner authorization, and independently evidenced restoration prerequisites.
6. Refine display sizing and image quality.

Do not restart the demonstrated synthetic provider-through-TextureView pipeline. Build the independent display host and genuine Type111 path on the existing implementation. Do not expand generic simulators or start another synthetic benchmark.

## Repository guide

| Area | Contents |
|---|---|
| `src/` and `native/` | Negotiation models, existing receiver/provider engine, and native/JNI code |
| `android/` | API 17 receiver, decoder, TextureView, independent display host, and laboratory adapters |
| `tests/` | Offline, native, and Android contract/regression coverage |
| `tools/` | Build, verification, safety, and repository-maintenance tools |
| `docs/` | Current status, architecture, development setup, testing, and safety rules |
| `research/` and `step-reports/` | Dated research and campaign evidence; read each scope and limit before relying on a result |

Start with [current status](docs/status/current.md), [active blockers](docs/status/blockers.md), [integration readiness](docs/status/integration-readiness.md), and [development setup](docs/getting-started/development-setup.md).

## Development and testing

For the configured offline regression suite:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install --disable-pip-version-check -r requirements-test.txt
PYTHON=.venv/bin/python ./tools/run_tests.sh
```

The suite may also require Node.js for the visual simulator checks. Read [testing instructions](docs/development/testing.md) for the complete local setup. API 17 builds use the project's pinned Android SDK, JDK, and NDK; follow [development setup](docs/getting-started/development-setup.md) and [tool guidance](tools/README.md). Run emulator-only checks through the guarded project runners. Never use Honda ADB or run vehicle-facing commands as part of ordinary development.

Maintainer workspaces use the ClarityLink USB Studio environment so project files, toolchains, build products, and temporary outputs remain on the external project drive. Contributors should follow the tool paths documented for their own environment and avoid duplicating large toolchains.

## Collaboration

Contributions are useful in offline original-JMCS analysis, native/API 17 integration, provider-to-decoder lifecycle tests, independent display-host behavior, and evidence review. Please keep changes source-backed, synthetic where runtime proof is needed, and explicit about what each result does not prove. Do not submit vehicle modifications, authentication bypasses, third-party credentials, raw Honda captures, or firmware.

## Safety and licensing

`safeForHonda() == false`. No vehicle operation is authorized by this README or by offline research. Do not connect to Honda ADB, modify installed JMCS, alter firmware or boot configuration, interfere with factory displays or warnings, or change vehicle controls.

See the [vehicle-testing policy](docs/safety/vehicle-testing.md) for the complete boundary. No software license has been selected. Do not assume the repository grants permission to reuse its contents; see the [license decision](docs/project/license-decision.md).
