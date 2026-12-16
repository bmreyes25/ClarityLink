# CL-T111-CONSOLIDATION-01 — repository consolidation and navigation reset

**Audit date:** 2026-12-15

**Canonical remote checkpoint:** `origin/main` `c128322a7727df4dbe967f0e3983fbe596f1acea`

**Task branch:** `integration/civicaltscreen`
**Tracking:** [Issue #217](https://github.com/bmreyes25/ClarityLink/issues/217), Project #2 In Progress

## Decision

Phase 1 is navigation video only: native Apple Maps and Google Maps in the Clarity's existing cluster navigation region, while factory Type110 CarPlay and the rest of the factory center-display and vehicle behavior remain intact. ClarityLink is adding secondary-display support absent from the original receiver. The project will reuse the existing ClarityLink media engine. Music UI, popup suppression, and expanded cluster layout are excluded from Phase 1.

The Civic implementation is a valuable compatibility reference, not a Clarity-compatible drop-in. Use ordinary display lifecycle, buffering, keyframe, and layout concepts only after provenance and redistribution review. Keep authorized Type111 input as a separate blocked boundary. Do not implement protected key interception, protocol manipulation, or privileged receiver deployment.

## Branch and PR disposition

| Ref | Current state | Disposition |
|---|---|---|
| `main` | Canonical remote `c128322a`; local main worktree was two commits behind before fetch. | Canonical shared ClarityLink code, media engine, documentation, and existing research. No direct main edits. |
| `integration/civicaltscreen` | New clean task branch from the exact remote main SHA; current changes are documentation only. | Keep for reviewed, redistributable navigation display/media compatibility work. Share the existing media engine; do not copy a second app or engine. |
| PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) | Open against main at base `37c43aff`; exact-head hosted checks inspected as passing, no independent approval; main has since advanced. | Keep open for component review. Do not merge blindly. Rebase/retarget only after receiver-related files are separated from the Phase 1 scope and reviewed. |
| PR [#213](https://github.com/bmreyes25/ClarityLink/pull/213) | Open and stacked on #210; exact-head hosted checks inspected as passing, including API 17 x86 runtime and CodeQL. | Preserve the project-owned shared display/media pieces for review. Rebase only after #210 disposition; do not keep this as a duplicate engine or second application. |
| PR [#215](https://github.com/bmreyes25/ClarityLink/pull/215) | Closed on 2026-12-15 as non-mergeable; branch remains remote and public. Its latest inspected API 17 x86 runtime check passed. | Do not merge or cherry-pick its tree. Preserve the branch/history for audit. Extract no code until file provenance and redistribution terms are resolved. |
| PR [#212](https://github.com/bmreyes25/ClarityLink/pull/212) | Open dependency-only PR; inspected checks passed. | Handle separately through ordinary dependency review; not part of display consolidation. |

No branch with unique unmerged work was deleted. PR #215 closure prevents merging through that PR but does not erase its branch, commit history, or discussion.

## Public safety and licensing

- PR #215's public tree and public CivicAltScreen discussion include receiver interception/decryption implementation details, privileged deployment and boot-persistence mechanisms, restoration code, and music-overlay/popup behavior. That content is outside the supported ClarityLink implementation and Phase 1 scope. The main branch does not contain the port directory at the audited checkpoint.
- The public discussion also describes protected session-material handling. This report intentionally does not reproduce those instructions. No receiver code or those procedures were copied to `integration/civicaltscreen`.
- Gitleaks scanned remote branch history and found two generic-api-key matches. Both are false positives on the `android_api17_compatibility` schema field in `docs/diagnostics/evidence-coverage.json`; no credential value was found by the scan. GitHub secret scanning is disabled. This is not a claim that all possible sensitive material has been independently certified absent.
- Remote branch-tip trees contain no tracked APK, JAR, `.so`, firmware, ODEX, DEX, key, or certificate artifacts. The latest PR #215 Actions run exposes two small runtime-receipt artifacts, not a built APK. Four generated local Civic build outputs were preserved in a private Git stash and are outside the task scope.
- CivicAltScreen's repository declares no license. Its developer's [public issue response](https://github.com/carl0sra1n/CivicAltScreen/issues/1) grants reuse/adaptation with attribution, but does not state public source redistribution terms in license form. Get explicit clarification before copying source into a public branch. No third-party Civic source was added in this task.
- The repository rule prohibits force-push and branch deletion while unique unmerged work is unpreserved. Therefore no history rewrite, branch deletion, or issue-comment deletion was attempted. PR closure is only a merge-prevention step; historical public exposure remains unresolved. GitHub's [sensitive-data removal process](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/removing-sensitive-data-from-a-repository) distinguishes actual secrets from non-sensitive code and may require coordinated history changes and support dereferencing. This audit found no credential match requiring rotation or a support request.

## PR #215 and branch-history exposure

**Observed exposure:** source files and implementation guidance are reachable in a public draft PR branch and its discussion. They include receiver interception/decryption, privileged installation/persistence, restoration, Now Playing, and popup-suppression functionality. These were never merged into `main` at the audited checkpoint. No credential value was detected by the history scan; GitHub secret scanning is disabled.

**Action taken:** closed PR #215 as non-mergeable, kept the branch and commit history preserved, excluded its implementation from the clean compatibility branch, and recorded that it must not be merged or cherry-picked.

**Still required:** public history is not purged. Do not claim it is. Any later cleanup must preserve unique work, cover all affected refs, coordinate dependent branches, and follow the repository's no-force-push rule. A new commit deleting the files would not remove their historical copies.

## Private evidence inventory

Read-only checks of the existing December 15 USB recovery archive found:

- Factory platform inventory and app/framework/native-library, graphics, display, and framebuffer records.
- Factory HondaHack backup metadata: package `cn.autohack.hondahack`, version `7.7.7`, version code `1`. The Civic developer's report of build 694 applies to his Civic, not this Clarity archive.
- Both built-in and HDMI logical displays at 800×480 near 60 Hz and two Tegra framebuffer entries.
- The 341-entry final archive manifest and 325-entry system manifest verified against their files. The top-level artifact and permissions manifests are retained in the private archive.

These checks establish inventory and checksum consistency only. They do not verify a complete restoration sequence, recovery prerequisites, or safe vehicle deployment. No additional RAM dump is needed for the independent application and decoder work.

## Provisional display and acceptance

Use a configurable laboratory profile of 800×480 logical display, 584×192 navigation region, y=20, and 60 FPS target. The region, offset, and frame-rate target come from Civic developer findings and remain unmeasured for the Clarity. No vehicle deployment profile is accepted.

Phase 1 acceptance is tracked as 0/13 at vehicle level:

1. Genuine independent iPhone-origin Type111 navigation.
2. Factory Type110 remains functional simultaneously.
3. Apple Maps works.
4. Google Maps works.
5. Navigation is correctly presented in the Clarity region.
6. Native speedometer and power indicator remain visible.
7. Factory warnings and reverse camera retain priority.
8. Factory audio, Siri, touch, and steering controls are preserved.
9. Reliable video startup and stable frame delivery.
10. Clean disconnect and reconnect.
11. Acceptable CPU, memory, and thermal behavior.
12. Complete independently verified factory restoration.
13. Public source, privacy, and safety review passes.

Synthetic fixtures and Civic results support engineering, but satisfy none of these vehicle-level criteria.

## Repository organization

Keep and reuse the existing `android/`, `native/`, `src/`, `tests/`, `tools/`, `docs/`, `research/`, `step-reports/`, and `third_party/` directories. Do not move files merely to match a proposed tree. Keep one current-status document, this master roadmap, and one next-action document; historical reports remain evidence, not active work orders.

## Next implementation

The previous API 17 decoder A/B proposal is canceled as an active task. Preserve its source, tests, and results as historical evidence; do not repeat emulator decoder or QEMU qualification. The active next action is **[CL-T111-NAV-APP-01](next-action.md)**: build the navigation-only API 17 / ARMv7 application on the existing shared engine, with configurable Civic-derived geometry and no music UI. After the build and focused offline contract checks, qualify target-specific behavior on representative Honda-generation NVIDIA hardware with an attached secondary display.

The hardware bench requirements are NVIDIA MediaCodec startup and sustained output, concurrent stream behavior, memory/CPU/frame timing/temperature measurements, secondary-display presentation, application startup/shutdown/surface-loss cleanup, and factory-display restoration assessment. The authorized receiver-media boundary, physical Clarity geometry, factory warning priority, and complete restoration remain separate blockers. No vehicle modification or deployment is authorized. `safeForHonda()` remains false.

## Experiment record

`QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION`

- **Question:** Does CivicAltScreen provide a useful compatibility reference for the Clarity, and can its current port be integrated safely?
- **Method:** Fetched origin; compared all five remote branch heads and open PRs; checked exact PR heads/bases and hosted checks; reviewed PR #215 changed paths/history and the public developer discussion; scanned remote Git history with Gitleaks; inspected Actions artifact names; inventoried the private December 15 archive and verified its final/system manifests.
- **Observation:** The Civic developer reports working dual-screen maps on a related Civic. Clarity-specific API 17 and display artifacts exist, but the candidate decoder first-frame case fails and a verified secondary guest display is missing. PR #215 includes out-of-scope receiver/deployment code and remains public after closure. The upstream repo has no declared license. Private factory inventory checksums pass; restoration is not independently qualified.
- **Conclusion:** Reuse the display/media concepts only after source review and explicit redistribution clarification. Keep the shared engine and receiver boundary separate. Do not merge #215 or run another generic receiver campaign.
- **Next action:** Implement the navigation-only app and then scope representative-hardware qualification; track the receiver-media boundary, source terms, and public-history remediation separately.
