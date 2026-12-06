# CL-JMCS-SECONDARY-DISPLAY-44 — execution report

## Result

The campaign completed an offline evidence reconciliation across the actual JMCS callback result, the Mitsubishi renderer, preserved physical-display evidence, and the recovery corpus. **No production code change was justified**: the necessary receiver-owned Type111 and display-host Surface contracts are still missing. Existing capability planning remains lab-only, and `SecondaryDisplayHost` continues to block Honda production admission. No new simulator or duplicate callback proof was added.

## Question → method → observation → conclusion → next action

**Question →** Can Campaign 43's real JMCS-to-DSO operation now provide a supported secondary display profile or media/rendering handoff, and can existing recovery material restore the head unit if startup fails?

**Method →** Use the guarded USB worktree based on PR #197; inspect existing static receiver/service analysis and saved display captures; inspect the actual ClarityLink capability and Presentation implementations; examine the preserved live init/service and system helper relevant to recovery; compare HondaHack's bundled helper and consult official Apple, Honda, and Mitsubishi service pages. Keep all proprietary bytes and raw evidence in the USB private area.

**Observation →** JMCS supplies a real seven-entry default display dictionary (960×540, 60 FPS, zero physical dimensions) to the Campaign 43 test callback. The receiver's examined path still creates one Honda screen and the proxy callback table is singleton. The ExternalDisplay host owns three full-frame Android roots; its reviewed Binder API is not a decoded-video/Surface sink. HondaHack's proven graphics route is an in-process View insertion through Xposed. The HondaHack cast's 584×191 region is layout-local. Physical photos paired with Display 1 frames confirm that Display 1 is not a complete image of the cluster, but do not establish the transform or navigation aperture. A live-captured root startup helper provides a conditional recovery lead only after Android init is running; it is not an independently verified recovery route if Android fails.

**Conclusion →** Do not promote the test callback to production or serialize guessed Type111 geometry. Do not add a separate Presentation path or try to take ownership from the Honda host. Keep `safeForHonda() == false` and `GENUINE_MEDIA_SOURCE_UNAVAILABLE`. Backups plus a conditional Android startup hook still do not establish independent restoration.

**Next action →** Obtain exact-version, OEM-authorized receiver stream and display-host admission/revocation contracts. If supplied, validate a no-media, offline registration/revoke cycle before any vehicle-specific test proposal. Ask an authorized service provider or Honda/Mitsubishi support for an exact-unit restoration procedure and required interface/tooling; do not exercise the privileged helper.

## Work performed and findings

| Track | Result and evidence class |
|---|---|
| Type111 descriptor requirements | **Source-backed:** Apple's R15 presentation describes per-display physical size/resolution, view/safe-area geometry, and concurrent H.264 streams. Honda's examined `CopyDisplaysInfo` selects the main screen, and the singleton proxy callback does not give independent stream dispatch. **Unverified:** Honda-authorized Type111 capability/SETUP/media callback. |
| ClarityLink capability code | Existing `capabilities.py` plans Type111 only in `SYNTHETIC_LAB`; native info augmentation is synthetic/test scoped. No production format owner can be linked to the Honda display-info defaults because their physical size is zero and no negotiated media format is supplied. No file changed. |
| Mitsubishi rendering | **Source-backed:** ExternalDisplayOutService owns full-frame bottom/main/interrupt roots on logical Display 1; ExternalDisplay AP Binder is control/status; no reviewed API accepts `Surface`, H.264, or a decoded frame. HondaHack's View insertion uses Xposed in the host process. **Unverified:** ordinary-app `Presentation` admission, independent Surface compositing and real Navigation content ownership/revoke. Existing `SecondaryDisplayHost` already guards production and withdraws on display changes/removal; no source defect justified editing it. |
| Physical geometry and warnings | **Previously physically observed, not newly tested:** 800×480 Display 1 does not equal the full physical instrument cluster; the physical photo includes status/gauge regions absent in the corresponding capture. **Unknown:** physical crop/transform, safe rectangle, exact Navigation ownership, and general warning priority. One saved warning-preemption case is not a universal priority rule. |
| Recovery | **New targeted static observation:** init config in the preserved live system starts a helper that matches a HondaHack-bundled root recovery helper and checks removable storage after startup. This may be a conditional path if Android reaches init and mounts USB. It has not been run, is not established as manufacturer-supported, and does not help if init cannot execute. Original boot/recovery/NOR/system/JMCS artifacts remain backups only. **External dependency:** exact-unit service restoration procedure/tool/interface, or independent boot/board recovery capability and evidence. |
| Third-party implementation references | Apple's official guidance confirms the required contract elements. LIVI and other receiver projects show independent stream setup/receiver lifecycles, but their protocol/authentication/provider contracts are not Honda-authorized and cannot be transplanted as a production interface. No code was copied. |

## Implementation decision

No code or test source changed. The existing production gates are the correct behavior in the absence of a verified interface. Implementing display-role serialization, geometry, a second JMCS registration, an external Surface, or recovery operation would require inferred authority or ownership. This is a deliberate evidence-based decision, not a claim that the missing receiver functionality has been implemented.

The minimum receiver-side contract must define session/stream identity, authenticated authority, negotiated codec and dimensions, physical display profile, buffer ownership, callback threading, EOS/failure, generation, revocation, and teardown while leaving Type110/audio/calls/Siri under factory ownership. The minimum display-side contract must define signed/authorized caller, active logical display and Navigation page ownership, physical transform/view area/safe area, Surface ownership, warning interruption, process/host death, stale-frame clearing, and restoration. No examined Mitsubishi Binder or HondaHack interface supplies these guarantees.

## Recovery classification

| State | Current evidence | Readiness |
|---|---|---|
| JMCS fails, Android init otherwise works | Conditional root startup helper exists in the captured live snapshot; execution/recovery payload not validated. | Lead only; not an approved restore method. |
| Factory display/services partially fail | Same startup dependency; helper execution and service dependencies unknown. | Unproven. |
| Android boot/init fails | Startup helper cannot be relied upon; preserved images are not a write-back route. | No independent recovery demonstrated. |
| Normal diagnostics inaccessible | No exact-unit bootloader/recovery-mode/board procedure established. | Missing manufacturer/professional service procedure and compatible equipment. |

The Honda service site documents service reprogramming generally, while Mitsubishi's service information portal is subscription-gated. Neither page establishes a recovery procedure for this exact Clarity MY16ADA/VCM30T30 image. No cost was incurred and no account/VIN query was made.

## Smallest decisive next experiment

There is no justified physical display experiment yet: it cannot establish the missing OEM authority contract and could alter window ownership or obscure warnings. The smallest decisive next step is to obtain exact-version documentation or an OEM-authorized sample for (a) receiver Type111 delegation and (b) display-host Surface admission/revocation/restoration. For recovery, the smallest decisive input is a version-matched service procedure that identifies the recovery entry point, required tool, image acceptance rules, and behavior when Android does not boot. A future controlled Presentation/warning diagnostic would require independent recovery evidence, technical/safety review, and separate owner authorization; none is authorized here.

## Verification and publication

This campaign changed documentation only. Per `AGENTS.md`, no full code regression suite or emulator run was needed because executable source did not change.

- `python3.14 tools/check_public_safety.py --staged --trusted-ref origin/codex/cl-jmcs-functional-integration-43` — **PASS**, 3 staged files.
- `python3.14 tools/check_source_discovery.py` — **PASS**, 0 ignored source-like files.
- `git diff --cached --check` — **PASS**.
- `python3.14 tools/check_repo_health.py` — **FAIL, pre-existing baseline**: CL-R0 build-script review-scope hash mismatch and five historical step reports missing from the index. The same six findings reproduce unchanged on clean Campaign 43 base `81215b5a1dad159028a3202bef1ebbff28b96d53`; no Campaign 44 path is reported missing and curated links report 0 broken.
- Full unit/API17 emulator suite — **not run** because no executable code changed.

**Boundary:** no Honda connection, live ADB, live iPhone, vehicle write, receiver patch, firmware operation, privileged recovery-helper invocation, warning test, or credential/authentication change. The public report includes no proprietary binary, raw capture, disassembly, helper body, private path, credential, or VIN. `safeForHonda() == false`.
