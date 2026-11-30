# CL-REPO-CONSOLIDATION-19 — repository consolidation record

**Updated:** 2026-11-30
**Repository:** `bmreyes25/ClarityLink`
**Baseline:** fetched `origin/main` at `d3635407ee24066e388d9fd91bbbc1ba0036bd45`
**Resulting main after PR #181:** `1f2d68650178b37dbcaac560a2d37aee01096924`

## Integrated public-safe work

- PR #176 corrected stale source-lock hashes and passed its required checks.
- PR #177 repaired native transaction retry handling, ARM Thumb setup, and response-size/ownership coverage.
- PR #178 consolidated the reviewed native Type111 synthetic transaction and receiver stack. It corrected a short-UUID read boundary and stock-response ownership paths, and removed unsupported claims that fixtures represented a recovered Honda ABI or identifier. The adapter remains synthetic-only.
- PR #179 recovered the unique opt-in behavior from superseded PR #161. `/info` augmentation is disabled for zero-initialized profiles and requires the explicit synthetic policy.
- PR #181 ported PR #127's unique host-memory raster/lifecycle prototype onto current main. Review found that clearing a surface had reset timestamp fencing and that RGB24 conversion allocated expanded bytes before enforcing bounds. The corrected code keeps timestamps monotonic through clear, caps expanded synthetic frames at 4 MiB before allocation, and uses neutral 640×360 fixture bounds. No Honda or Android display API is involved.
- PR #155 was closed after checking its 21 response-delivery tests against main: every test is present, with further state and ownership coverage, in PR #177. Its two clean worktrees and remote topic ref were retired; the local branch remains as a recovery reference.
- Superseded PRs #145, #127, #152, #153, #173, #174, and #175 were closed after their useful, reviewed public-safe work was incorporated or superseded. Their clean campaign worktrees and topic refs were retired after preservation was verified. PR #161's unique opt-in change was carried forward in #179. The old local #127 commit remains as a recovery ref.
- PRs #119 and #172 were closed because their root diagnostic paths conflict with current repository authorization; the current bounded C-P path does not permit root. Their clean worktrees and local branches were preserved. No Honda or vehicle operation was performed.

## Verification and reviews

- The listener-reservation regression tests and Unicorn native harness ran on the fetched pre-consolidation baseline: 98 tests and four subtests passed. Neither previously reported issue reproduced.
- The full offline runner passed on the exact PR #178 and #179 candidate trees: 2,753 passed, 33 skipped, and 65 subtests; smoke and simulator checks also passed.
- PR #179 exact-head hosted Offline CI, CodeQL, and protected safety checks passed before normal merge. Its merge commit is `a3fb1f2ef33ccad3447e4bc87aa43e0b162e8f78`.
- PR #181 exact-head hosted Offline CI, CodeQL, and protected safety checks passed before normal merge. Its merge commit is `1f2d68650178b37dbcaac560a2d37aee01096924`; the full local runner passed with 2,767 tests, 33 skipped, 65 subtests, smoke checks, and simulator checks. Fourteen focused host-raster tests passed, including the two review-driven regressions.
- Separate code and security reviews found no remaining blockers for the synthetic changes. ECC was unavailable, and no human safety certification is claimed.

## Unresolved work and preservation

- The dependent CL-T111-LAB-03 / CL-R12 API 17 PR chain was reviewed but not merged. On its latest workload A/B run, the candidate improved relative to baseline yet missed all three unchanged gates: 16.160 vs 13.333 FPS (minimum 27), 59.206 vs 84.839 ms p95 latency (maximum 50), and 0.461 vs 0.556 dropped-frame fraction (maximum 0.10). Keep the negative result and investigate the dominant pixel conversion / bitmap installation path; do not relax thresholds. Its lifecycle and runtime work remains a separate, incomplete stack.
- All remaining open PRs received a read-only dependency/status triage. They were not all rebased, source-reviewed, or rerun at current head; no unreviewed PR is represented as integrated. The #162–170 lab stack remains useful but incomplete, with #170 missing its unchanged FPS, p95 latency, and dropped-frame gates. PR #126 contains Honda-derived implementation symbol disclosures and remains unmerged pending sanitization and fresh review. PRs #166/#167/#171 have stale collector source-lock CI failures. PRs #146–151 have no current checks or review. Other stale, dirty, research, and dependency PRs remain preserved for separate review.
- The primary checkout's owner changes, other dirty worktrees, and private research were preserved. No Honda evidence was staged or published, and no vehicle operation occurred.

**Required status remains:** `HONDA_TYPE111_NOT_PROVEN`; `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED`; `safeForHonda() == false`.

## Follow-up closeout

- PR #182 completed the closeout documentation and is part of current `origin/main` at `3f095303648dd423c65ab031d01332066ac08e44`. A permanent clean canonical checkout is established at `ClarityLinkStudio/worktrees/canonical-main`; its `HEAD` matches live `origin/main`.
- The publication Stop hook now uses Codex's event `cwd` to locate the active task worktree before running the existing scoped task and remote publication checks. PR #183 contains this one-file change; local syntax and workspace-selection smoke checks passed, and hosted Offline CI, CodeQL, and public-safety checks passed. It remains open pending independent review.
- Read-only source/status review of the remaining 28 PRs found no PR demonstrably superseded by #176–182 and no merge-ready PR. Keep the API17 performance stack for its separate task. PR #126 still needs Honda-derived disclosure sanitization; #166/#167/#171 and #156/#158–160 need current-baseline verification; #146–151 need checks and reviews. The other open work also lacks a basis for closure or merging under the existing review requirements. PRs #183 and #184 are also open, bringing the total to 30.
- The original main checkout still has 23 dirty paths (19 modified and four untracked). Their mixed engineering, research, and Honda-derived content was left intact and unpublished. There are 24 dirty worktrees in total at this follow-up; changes and ignored outputs were preserved. The duplicate `/private/tmp` canonical worktree and stale registrations for already-missing worktrees were retired after checking the permanent checkout and live main.
- No PR was merged or closed during this follow-up. Remaining dirty worktrees and open PRs are preserved for their owners or dedicated follow-up tasks; no vehicle operation occurred.

**Follow-up required status remains:** `HONDA_TYPE111_NOT_PROVEN`; `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED`; `safeForHonda() == false`.
