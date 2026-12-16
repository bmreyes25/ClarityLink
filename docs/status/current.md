# Current status — 2026-12-15

This is the authoritative project status. The [master roadmap](../roadmap/claritylink-master-plan.md) defines the Phase 1 and Phase 2 gates; [next action](next-action.md) names the one active implementation task. Generic simulator/QEMU development and repeated emulator decoder qualification are removed from the Type111 critical path. Existing simulator source, tests, and evidence are retained as historical or fast offline regression support.

## Objective

ClarityLink is adding secondary-display support that the original Clarity receiver does not implement. **Phase 1** is native Apple Maps and Google Maps video in the existing cluster navigation region, with factory Type110 CarPlay on the center display and factory audio, touch, Siri, steering controls, gauges, warnings, and reverse camera retained. Music overlays, music menus, and popup suppression are excluded. **Phase 2**, expanding navigation beneath the speedometer, is deferred until Phase 1 works reliably.

The existing ClarityLink media engine is the shared media path. A legitimate iPhone-origin Type111 handoff and supported secondary-display presentation remain unverified integration boundaries. No protected key interception, protocol manipulation, or privileged receiver deployment is part of the plan.

## Repository and hosted state

- Canonical fetched `origin/main`: `6230161b1c64ccb2bcf122cf074699ee058e1497`, the merge commit for PR #218.
- Documentation baseline: `integration/civicaltscreen` was merged through PR [#218](https://github.com/bmreyes25/ClarityLink/pull/218) and remains published. Its hardware-first follow-up is on `codex/cl-t111-hardware-first-01`, based on the merged checkpoint, with PR [#220](https://github.com/bmreyes25/ClarityLink/pull/220) open against `main`; no CivicAltScreen source has been imported.
- Tracking issue [#217](https://github.com/bmreyes25/ClarityLink/issues/217) is closed and Done in Project #2. Navigation-only app implementation is tracked by issue #219, Ready in Project #2. PR #218's Offline CI, CodeQL, and analyzers passed on its published exact head; two unrelated gated workflows failed at startup with zero jobs and no logs.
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
- No genuine iPhone-origin Type111 media has reached the ClarityLink engine on the Honda platform. No independent physical cluster presentation, Clarity warning-priority proof, thermal/resource acceptance, or independently qualified factory restoration is established.

## Public-source and privacy assessment

The remote-branch Gitleaks scan covered 513 commits. It reported two matches, both false positives on the `android_api17_compatibility` schema field in `docs/diagnostics/evidence-coverage.json`; no credential value was found by that scan. GitHub secret scanning is disabled, so there is no hosted secret-alert result. The remote branch tips contain no tracked APK, JAR, native library, firmware, or Android package artifact. The two Actions artifacts on the latest PR #215 run are small runtime receipt files, not APKs.

PR #215 and the public CivicAltScreen compatibility discussion contain receiver interception/decryption implementation material and privileged deployment/persistence guidance. They also include Now Playing and popup-suppression features that Phase 1 excludes. Those materials are not carried onto this branch. The source owner granted reuse/adaptation with attribution in [CivicAltScreen issue #1](https://github.com/carl0sra1n/CivicAltScreen/issues/1), but the upstream repository declares no license and public redistribution terms still need explicit confirmation before importing copied source.

## Current gates

- `safeForHonda()` remains `false`.
- No vehicle, Honda receiver, Honda ADB, or connected-iPhone operation occurred in this task.
- Private factory artifacts and captures remain in the USB archive; none were copied to Git.
- Public history cleanup is incomplete. PR #215 is closed, but its branch and public discussion remain reachable. The repository rule forbids force-pushes and branch deletion while unique unmerged work is unpreserved; no history rewrite or deletion was attempted.
- Project acceptance remains **0/13** at the vehicle level. Civic reports and synthetic tests do not satisfy any end-to-end acceptance item.

## Hardware-first next step

The next implementation task is a navigation-only API 17 / ARMv7 application build on the shared media engine, with configurable provisional geometry (800×480 display, 584×192 region, y=20, 60 FPS target) and no music UI. It must produce a reproducible build and fast offline contract checks before any representative-hardware qualification. The hardware bench must then characterize NVIDIA MediaCodec output, concurrent streams, CPU/RAM/thermal load, secondary-display presentation, startup/shutdown/cleanup, and factory-display restoration prerequisites. No suitable representative bench has been qualified or demonstrated in this session.
