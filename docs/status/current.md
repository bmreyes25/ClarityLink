# Current status — 2026-12-15

This is the authoritative project status. The [master roadmap](../roadmap/claritylink-master-plan.md) defines the Phase 1 and Phase 2 gates; [next action](next-action.md) names the one active implementation task. Generic simulator/QEMU development and repeated emulator decoder qualification are removed from the Type111 critical path. Existing simulator source, tests, and evidence are retained as historical or fast offline regression support.

## Objective

ClarityLink is adding secondary-display support that the original Clarity receiver does not implement. **Phase 1** is native Apple Maps and Google Maps video in the existing cluster navigation region, with factory Type110 CarPlay on the center display and factory audio, touch, Siri, steering controls, gauges, warnings, and reverse camera retained. Music overlays, music menus, and popup suppression are excluded. **Phase 2**, expanding navigation beneath the speedometer, is deferred until Phase 1 works reliably.

The existing ClarityLink media engine is the shared media path. A legitimate iPhone-origin Type111 handoff and supported secondary-display presentation remain unverified integration boundaries. No protected key interception, protocol manipulation, or privileged receiver deployment is part of the plan.

## Repository and hosted state

- Canonical fetched `origin/main`: `d39af94904c453bc1588c3fd059bab973392b174`, including merged PRs #218 and #220.
- The `integration/civicaltscreen` compatibility branch is published at the same main checkpoint. No CivicAltScreen source has been imported; its source redistribution terms remain unresolved.
- Tracking issue [#217](https://github.com/bmreyes25/ClarityLink/issues/217) is closed/Done. Navigation-only app issue [#219](https://github.com/bmreyes25/ClarityLink/issues/219) is In Progress. Profile checkpoint PR [#223](https://github.com/bmreyes25/ClarityLink/pull/223) remains open and unmerged. Stacked [PR #224](https://github.com/bmreyes25/ClarityLink/pull/224) contains the candidate app and H.264 startup gate; local checks passed and hosted checks are pending. PR #223 has Offline CI and all CodeQL analyzers passing. Failed predecessor PR #222 is closed with its branch preserved. PR #218's Offline CI, CodeQL, and analyzers passed; two unrelated gated workflows failed at startup with zero jobs and no logs. PR #220's Offline CI, CodeQL, and all five analyzers passed before merge.
- PR [#215](https://github.com/bmreyes25/ClarityLink/pull/215) is closed as non-mergeable. Its public branch and history remain preserved. Closing the PR did not purge branch commits or discussion.
- PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) remains open against `main`, based on the earlier `37c43aff` main SHA. Its last inspected checks passed, but the PR is two main commits behind and has no independent approval.
- PR [#213](https://github.com/bmreyes25/ClarityLink/pull/213) remains open and stacked on #210. Its last inspected hosted checks, including API 17 x86 runtime and CodeQL, passed. It still needs a clean integration sequence and review against the navigation-only scope.
- PR [#212](https://github.com/bmreyes25/ClarityLink/pull/212) is a separate dependency update; its inspected checks passed. It does not belong in the display integration stack.

See the [consolidation report](consolidation-reset.md) for branch disposition, public-safety findings, license boundary, and audit limits.

## Evidence reconciled

- The December 15 factory archive inventory records Android 4.2.2/API 17, ARMv7, two logical 800×480 displays near 60 Hz, and two Tegra framebuffers. This is platform evidence, not physical cluster aperture or warning-priority acceptance.
- The Clarity HondaHack backup package metadata is `cn.autohack.hondahack`, version `7.7.7`, version code `1`. CivicAltScreen's developer separately reported HondaHack build 694 on his Civic; that is not the Clarity version.
- The archive's 341-entry final manifest and 325-entry system manifest verified. This confirms those archived files match their manifests; it does not prove complete restoration or a successful recovery procedure.
- The Civic developer reports Apple Maps and Google Maps on his Civic using a 584×192 region at y=20 and 60 FPS. These remain provisional Clarity lab assumptions: logical display 800×480, region 584×192, y=20, target 60 FPS. Keep them configurable and unqualified for vehicle use.
- The independent media engine and API 17 lifecycle work include synthetic/laboratory results. Existing software-emulator decoder failures remain historical and are not an active blocker; they do not predict NVIDIA target performance. No simulator replacement will be developed to fill the hardware evidence gap.
- The independent navigation source set now contains a disabled API 17 activity, an unambiguous-secondary-display Presentation/SurfaceView adapter, and a media-session adapter that reuses the existing `Api17SurfaceH264Decoder`. The receiver/media boundary accepts only already-authorized clear H.264 configuration and access units; this project does not acquire or authorize that stream. The configurable profile remains logical 800×480, region 584×192, x=0/y=20, target 60 FPS.
- FFmpeg generated eight Annex-B H.264 access units (two IDRs and six predictive pictures) with separate SPS/PPS configuration. The pure-Java gate passed 17 assertions for config validation, pre-IDR predictive rejection, bounded GOP buffering/overflow, monotonic timestamps, stale generation rejection, surface reset, reconnect, and idempotent cleanup. This qualifies the queue policy only; it does not exercise Android MediaCodec.
- Build-tools 36.1.0 produced the standalone API 17 candidate APK locally without starting an emulator. Candidate path is the ignored task build output; SHA-256: `2644a79296c02f8f36b34ab3f29d6ed099aeb67aae61d3391fce83f2ed53ba69`. It contains one DEX file and no native libraries, permissions, fixtures, simulator classes, or music UI. The application and activity are disabled in the packaged manifest. Java DEX is ABI-neutral; ARMv7 runtime behavior remains unqualified. The APK was not installed or run.
- The focused candidate contract passed 3 tests. The full configured offline suite passed 2,781 tests, skipped 33, and passed 65 subtests plus the configured smoke, JavaScript regression, and whitespace checks. No emulator was started.
- No genuine iPhone-origin Type111 media has reached the ClarityLink engine on the Honda platform. No independent physical cluster presentation, Clarity warning-priority proof, thermal/resource acceptance, or independently qualified factory restoration is established.

## Public-source and privacy assessment

The remote-branch Gitleaks scan covered 513 commits. It reported two matches, both false positives on the `android_api17_compatibility` schema field in `docs/diagnostics/evidence-coverage.json`; no credential value was found by that scan. GitHub secret scanning is disabled, so there is no hosted secret-alert result. The remote branch tips contain no tracked APK, JAR, native library, firmware, or Android package artifact. The two Actions artifacts on the latest PR #215 run are small runtime receipt files, not APKs.

PR #215 and the public CivicAltScreen compatibility discussion contain receiver interception/decryption implementation material and privileged deployment/persistence guidance. They also include Now Playing and popup-suppression features that Phase 1 excludes. Those materials are not carried onto this branch. The source owner granted reuse/adaptation with attribution in [CivicAltScreen issue #1](https://github.com/carl0sra1n/CivicAltScreen/issues/1), but the upstream repository declares no license and public redistribution terms still need explicit confirmation before importing copied source.

## Current gates

- `safeForHonda()` remains `false`.
- No independent human technical review has yet been recorded for this change; the pull request review and hosted checks remain pending. No vehicle, Honda receiver, Honda ADB, or connected-iPhone operation occurred in this task.
- Private factory artifacts and captures remain in the USB archive; none were copied to Git.
- Public history cleanup is incomplete. PR #215 is closed, but its branch and public discussion remain reachable. The repository rule forbids force-pushes and branch deletion while unique unmerged work is unpreserved; no history rewrite or deletion was attempted.
- Project acceptance remains **0/13** at the vehicle level. Civic reports and synthetic tests do not satisfy any end-to-end acceptance item.

## Hardware-first next step

Issue #219 remains In Progress. Next is a representative API 17 Tegra hardware-bench qualification of the standalone candidate. Required evidence: Surface MediaCodec startup and sustained frame delivery from SPS/PPS plus IDR; concurrent stream capacity and decoder backpressure; CPU, memory, frame timing and thermal readings; secondary-display geometry/presentation; repeated startup, surface loss/recreation, disconnect/reconnect and process cleanup; and factory display restoration assessment. No suitable independent bench or connected secondary display has been qualified in this session. Genuine iPhone-origin Type111 delivery, Clarity warning priority, physical cluster geometry, recovery qualification and vehicle installation remain separate blockers. Do not use emulator or QEMU work to substitute for these measurements. Product Phase 1 remains 0/13; `safeForHonda()` remains false.
