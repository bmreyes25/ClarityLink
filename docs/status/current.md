# Current status — 2026-12-15

This is the authoritative project status. The [master roadmap](../roadmap/claritylink-master-plan.md) defines the Phase 1 and Phase 2 gates; [next action](next-action.md) names the one active implementation task. Generic simulator/QEMU development and repeated emulator decoder qualification are removed from the Type111 critical path. Existing simulator source, tests, and evidence are retained as historical or fast offline regression support.

## Objective

ClarityLink is adding secondary-display support that the original Clarity receiver does not implement. **Phase 1** is native Apple Maps and Google Maps video in the existing cluster navigation region, with factory Type110 CarPlay on the center display and factory audio, touch, Siri, steering controls, gauges, warnings, and reverse camera retained. Music overlays, music menus, and popup suppression are excluded. **Phase 2**, expanding navigation beneath the speedometer, is deferred until Phase 1 works reliably.

The existing ClarityLink media engine is the shared media path. A legitimate iPhone-origin Type111 handoff and supported secondary-display presentation remain unverified integration boundaries. No protected key interception, protocol manipulation, or privileged receiver deployment is part of the plan.

## Repository and hosted state

- Canonical fetched `origin/main`: `d39af94904c453bc1588c3fd059bab973392b174`, including merged PRs #218 and #220.
- The `integration/civicaltscreen` compatibility branch is published at the same main checkpoint. No CivicAltScreen source has been imported; its source redistribution terms remain unresolved.
- Tracking issue [#217](https://github.com/bmreyes25/ClarityLink/issues/217) is closed/Done. Navigation-only app issue [#219](https://github.com/bmreyes25/ClarityLink/issues/219) is In Progress on `codex/cl-t111-nav-app-01-clean`; profile checkpoint PR [#223](https://github.com/bmreyes25/ClarityLink/pull/223) is open with Offline CI and all CodeQL analyzers passing. Failed predecessor PR #222 is closed with its branch preserved. PR #218's Offline CI, CodeQL, and analyzers passed; two unrelated gated workflows failed at startup with zero jobs and no logs. PR #220's Offline CI, CodeQL, and all five analyzers passed before merge.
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
- The project now has a standalone `NavigationDisplayProfile` value object, defaulting to logical 800×480 and a 584×192 region at y=20 with a 60 FPS target. It is included in the disabled API 17 package but is not connected to an independent navigation activity or renderer. This profile does not qualify Clarity geometry.
- Build-tools 36.1.0 produced the API 17 disabled-candidate APK locally without starting an emulator. Candidate SHA-256: `cd81d842e207f168e479a850799917a973f92365db0af0fb9e5f3f3d025fea03`. It contains DEX only (no native libraries), declares API 17, and remains disabled at both application and activity levels. It was not installed or run. This proves build/package compatibility only, not a functioning navigation display or target runtime.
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

Issue #219 remains In Progress. The current PR packages the geometry value object only; the disabled candidate is still built from the lab application sources and is not a clean navigation-only app. Next, extract an independently buildable API 17 / ARMv7 navigation activity that reuses the existing engine without simulator fixtures or music UI. Then qualify NVIDIA MediaCodec behavior, concurrent streams, CPU/RAM/thermal load, secondary-display presentation, lifecycle cleanup, and factory-display recovery on representative hardware. No suitable bench has been qualified or demonstrated in this session.
