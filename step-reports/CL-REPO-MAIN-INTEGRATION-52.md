# CL-REPO-MAIN-INTEGRATION-52 — Main Integration and Campaign 53 Preparation

**Status:** PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) is
open against protected `main`; hosted checks are running and an independent
approving review is required before merge.

## Question → method → observation → conclusion → next action

**Question.** Can the current protected `main` revision and the full compatible
PR #197–204 Type111 stack be combined as one main-target review candidate while
preserving Campaign 51 fixes, engineering evidence, and production-disabled
behavior?

**Method.** Fetched the canonical remote, compared current `main` with PR #204,
finished PR #200's task transaction through the existing guard, created a clean
USB worktree from `origin/main`, reserved the exact candidate scope, merged the
PR #204 head, resolved the Stop-hook conflict by preserving the newer main
audit and adding the stack's failure-classification behavior, repaired the two
report indexes, and reviewed the native/provider/JNI/Android/negotiation paths.
No vehicle was contacted or modified.

**Observation.** Current `main` began at
`37c43aff9af8dc6c687aff17758774eb1e33bbd2`; PR #204 was at
`3c7215e3a66827dc2cd480708f661d0e10f0941c`, 31 commits ahead and 10 behind,
with 106 changed files. PR #200's exact live head
`70013a1b82d85d193e45169b92512396b266ce80` is an ancestor of PR #204. Its task
reservation was completed after temporarily aligning the open PR base to the
manifest's recorded `main` base; the PR was then closed as superseded. Its
branch and commits remain preserved in PR #204's ancestry.

The main-target candidate is `codex/cl-repo-main-integration-52` in
`/Volumes/ClarityLink USB Drive/ClarityLinkStudio/worktrees/cl-repo-main-integration-52`.
It begins at the fetched `main` SHA and contains the PR #204 stack as a merge
parent. The candidate retains current-main Stop-hook behavior, including the
main-specific live-SHA check, and adds the stack's precise task/worktree
failure messages and focused tests.

The candidate was committed and published through the guarded publisher as
`c8b114f1691ce2a0756728807b0c141fa2936f65`. PR #210 targets the literal
`main` branch, and `verify_remote_publication.py` confirmed the PR head, remote
branch, and local commit all match. PR #210 is open and not merged. At the time
of the initial publication, Offline CI and CodeQL checks were running; it had
no review submissions or reviewer requests. Earlier dependent PRs #197–204 remain open
while this candidate is pending review; they will not be closed before the new
candidate is reviewed and merged. PR #200 alone was closed after its head was
verified as preserved in PR #204 ancestry.

The first documentation-only status follow-up was published at
`a84a14bdb4dba14fcae9d10cd6f121612aa2834e`, without implementation changes.
This paragraph preserves both initial guarded publication receipts; PR #210
and the final campaign closeout identify the current head.

The six reports omitted from the indexes are now linked from both
`EVIDENCE_INDEX.md` and `step-reports/README.md`. Their report contents were not
rewritten. The historical CL-R0 digest pin for
`tools/build_cl_imp_03_apks.sh` remains unchanged. The recorded digest is
`33b19d13d3e39c733dce64ad32ed0539a790436e978173cdf536f12408329da3`; the
candidate file digest reported by the checker is
`5f03388c6a2b8ab0ea6c08fa254edd715e5db884b65daf3e5b8d1bc7c6bfaf5b`. Commit
`0e8e20c` changed the build-tools-version behavior after that historical review.
The checker also reports changed exact-content pins on `README.md`,
`docs/status/blockers.md`, `docs/status/current.md`, and
`docs/status/integration-readiness.md`, which were refreshed during Campaign
51. The original CL-R0 JSON and all pins remain unchanged; these current
contents are not represented as covered by the older snapshot. The six
report-index defects were independent and are now fixed.

The `alexpotv/Clusters` repository documents an Android 4.2.2 external-display
application for 10th-generation Civic head units. The project owner reports
that its developer said root was needed for vehicle telemetry, not rendering,
and that factory rendering remains under an app-owned independent window. That
is developer-reported Civic information, not independently verified evidence
of Clusters' operation or 2018 Clarity compatibility. Campaign 53 should
inspect its rendering/window ownership model without assuming the same handoff.

## Verification and review

Verification was run on the integrated candidate source tree. The configured
`tools/run_tests.sh` suite passed with 2,867 tests passed, 34 skipped, and 68
subtests passed. Its self-locator smoke (3/3), simulator contract/dual-screen/
guidance checks, Type111 failure twin, and whitespace check all passed. The
first collection attempt exposed identical pytest module basenames in
`tests/hook/` and `tests/tools/`; the tools test was renamed to
`test_publish_guard_worktree_scope.py`, both test files were preserved, and
the rerun passed.

Native `receiver_test` passed its dual ordering, stream isolation, 100-cycle,
malformed-input, production fail-closed, and resource-release cases. The
`authorized_media_provider_test` passed. The API 17 TextureView/secondary-host
APK built and passed `apksigner` verification using the USB SDK; SHA-256:
`4cbb6008f103b045b1d5569f8bf16c100cf439bc83c9dfab0d6c3b96499b1a34`. The
API 17/ARMv7 native extension proof built and passed ELF inspection using the
USB NDK; SHA-256:
`074ca87e9a45524dd1859f4f772d7ecdf1f6805a0d472176e911af0d3529f9f5`. The
first proof build identified an unquoted path in the NDK's target-specific
wrapper; the project build script now invokes the same pinned `clang` binary
directly with the same target flags. Eleven focused API17/worktree tests
passed. All outputs remain under this worktree's ignored USB `build/` folder.

Source discovery reported zero ignored source artifacts; the staged
public-safety audit passed all 113 candidate files; curated documentation links
had zero broken links, and all six omitted report entries are now indexed in
both indexes. Repository health still fails on the five exact-content CL-R0
pins listed above. No historical hash or approval was changed. The x86
emulator repair remains deferred. `safeForHonda() == false` is preserved; no
vehicle or Honda ADB operation occurred.

At PR head `a84a14bdb4dba14fcae9d10cd6f121612aa2834e`, hosted Offline CI
failed at `tools/check_repo_health.py` on the five exact-content CL-R0 pins;
its hosted regression stage did not run. This is the same failure reproduced
locally; the full configured local suite passed. CodeQL Actions, C/C++,
JavaScript/TypeScript, and Python analyses passed; Java/Kotlin was still
running at the last poll. A report-only update advances the PR head, so the
hosted workflow must be rechecked after that publication.

Branch protection requires one approving review; the authenticated account
`bmreyes25` is the only listed repository collaborator and authored the PR, so
no independent approval is available from that account. This report does not
claim approval or merge. Canonical `main` remains at
`37c43aff9af8dc6c687aff17758774eb1e33bbd2`; its README blob is
`2d75ed8bfbb1e92de55f3290605b4d1896650426`, while the candidate README blob
is `1fc957e0e7d04014273e314edae9ed5d0d73d779`. The default-branch README
therefore does not yet include the candidate. This is not a vehicle-safety
review or authorization.

## Campaign 53 handoff

Campaign 53 remains the next development campaign: continue offline original
JMCS secondary-display modernization, use the pinned Clusters source as the
primary comparative rendering reference, preserve factory Type110, and keep
all work away from the vehicle. The existing branch is not rewritten or
fast-forwarded until the Campaign 52 candidate is merged through the protected
review path.
