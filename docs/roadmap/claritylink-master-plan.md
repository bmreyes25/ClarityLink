# ClarityLink Master Roadmap

This is the authoritative milestone sequence. Statuses reflect verified project
state and existing GitHub issues; no dates or completion percentages are
inferred. The active receiver work order remains in
[next action](../status/next-action.md). Historical CL-MASTER-01 material is
retained below for provenance and is not an active task list.

## December 14 dependency decision

[Honda comparison and component decisions](../research/civicaltscreen-compatibility.md) prioritize fixed navigation and independent recovery. Synthetic restart and withdrawal passed on ARMv7. Optional track layout stays in the lab. Acceptance gates remain unchanged.

Retain the existing version numbers. Offline geometry-aware construction, validation, descriptor round-trip and restoration are demonstrated lab subchecks, with [limits recorded separately](../architecture/receiver-advertisement-inputs.md#december-14-evidence-and-limits). No 17a or 17b release is assigned.

| Open gate | Evidence required |
| --- | --- |
| 0.0.1.17 | Construct and validate the secondary descriptor against authoritative semantics. Peer acceptance is not an input to this gate. |
| 0.0.1.18 | Exercise an authorized, initialized receiver owner and its lifetime contract. Review lifetime and revocation before binding the lab descriptor to a receiver. |
| 0.0.1.19 | Observe receiver-generated publication, primary preservation and withdrawal with both prerequisites. |
| 0.0.2.0 | Establish actual peer negotiation independently. Genuine media and physical presentation require their own evidence. |

The accepted checkpoint remains 0.0.1.16. Neither a guest boot nor a signed APK advances it.

## Campaign 82

[A3 — integration unavailable in current evidence](../architecture/receiver-advertisement-inputs.md#campaign-82--initialized-jmcs-boundary).
Architecture A is the sole active path. Architecture C is frozen. Descriptor semantics (.17), initialized ownership (.18) and receiver publication with withdrawal (.19) remain open at 0.0.1.16.

## Earlier checkpoints

Campaign 76 joined the ARM lab producer and portable codecs through JNI.
Receiver-owned invocation remains open at **0.0.1.16**.

[Campaign 77](../status/next-action.md) permits offline Architecture C
research. ARM listener lifecycle passed. Active JMCS remains preferred
and factory session compatibility remains unverified.

## Architecture C development evidence

These internal labels track the [Campaign 81 experiment](../status/next-action.md)
independently of the product versions below. Architecture A stays preferred.
Use Audi MHI2Q as the primary architectural reference. Preserve factory
JMCS, Type110 and accessory ownership. The C development path provides
no replacement authority.

| Stage | Evidence and remaining gate |
|---|---|
| C0 | Pinned source and dependency inventory reviewed for local development. Redistribution review remains open. |
| C1 | All 60 protocol sources compiled with API 17 adaptations. |
| C2 | Selected components executed on the ARMv7 guest. |
| C3 | Loopback control and native lab display ownership share a receiver generation. |
| C4 | Primary control continued across rejected secondary registration and live native withdrawal on ARMv7. Development /info returned to primary-only bytes. Factory publication remains unverified. |
| C5 | Two persistent descriptors classified, no descriptor growth across 25 degraded and 25 withdrawal cycles. Loaded device budget remains unknown. |
| C6 | Blocked pending approved accessory transport, provider and integration rights. |
| C7 | Pending authenticated session. |
| C8 | Pending genuine primary and auxiliary media. |
| C9 | Pending authorized ClarityLink ingress. |
| C10 | Pending factory display integration. |
| C11 | Pending factory behavior and restoration evidence. |
| C12 | Pending independent offline release review. |

## Current milestones

1. **Native JMCS and media-processing foundation — synthetic foundation demonstrated.**
   The existing provider, ReceiverGeneration, JNI, MediaCodec, and TextureView
   path has been exercised with synthetic media (PR #204). Genuine JMCS
   Type111 admission is not established.
2. **Clusters-inspired independent Android display host — In Progress.**
   The independent window host reuses the existing TextureView output path in
   PR [#213](https://github.com/bmreyes25/ClarityLink/pull/213), stacked on the
   integration branch. Its current safety policy still rejects Honda
   admission; Presentation remains a lab option, not the required final host.
3. **Original JMCS secondary-display modernization — In Progress.**
   Campaign 64 implements a project-owned receiver display state/lifecycle and
   reuses Campaign 63's owner-factory interface. Campaign 65's authoritative
   receiver input specification is published at **0.0.1.16**. Campaign 66
   adds a policy-gated comparative lab descriptor builder/validator inside the
   existing state and advertisement path and links it into the existing API17
   ARMv7 shared-object build. Campaign 67 executes the producer and its
   lifecycle through that built DSO in an Android 4.2.2/API17 ARM emulator,
   verifies primary preservation, capability withdrawal, session replacement
   and cleanup, and removes an unnecessary NEON instruction requirement after
   a real SIGILL exposed the mismatch with the test CPU. This is lab behavior,
   not Honda production construction or JMCS integration. Campaign 69 adds
   physical dimensions and a geometry-derived ViewArea/SafeArea to the same
   builder, revalidating the nested structure and retaining-array ownership.
   This is newly authored protocol-informed functionality based on pinned
   comparative receiver evidence and the existing host model; it demonstrates
   that Honda need not have preexisting Type111 constructor code. It still
   does not establish Honda wire compatibility or a JMCS call site.
   Campaign 71 validates lab frame rate and copies the response without
   changing stock. Host plist checks and Android ARMv7 execution pass.
   [Campaign 72](../../step-reports/CL-T111-RECEIVER-INTEGRATION-72.md) connects
   a public receiver close to a native test and fixes pending parent revocation.
   [Campaign 73](../../step-reports/CL-T111-RECEIVER-LIFECYCLE-INTEGRATION-73.md) verifies
   native response selection, local write confirmation, peer receipt and
   withdrawal in a PlayPort development build with two added callbacks.
   [Campaign 74](../status/next-action.md) rules out the reviewed primary
   settings as an additive input. JMCS integration is blocked pending a
   supported contribution path.
   [Campaign 75](../status/next-action.md) verifies isolated receiver codecs
   on API 17 ARMv7. Keep the original head unit and active factory Type110.
   No external processor or replacement session is in scope.
   The previous
   status record already used 0.0.1.15 for a distinct evidence iteration, so
   Campaign 65 maps descriptor factory, initialized integration, and generated
   advertisement to the next available checkpoints 0.0.1.17, .18, and .19.
   Step 1 specifies available/unknown inputs but does not supply production
   descriptor semantics. Campaign 69 supersedes Campaign 68's conclusion that
   no further descriptor responsibility was independently implementable. No
   version-matched authorized receiver source/SDK or call-site contract was
   identified. Production Steps 2–4 remain open and
   **0.0.1.17 has not been assigned**. The 0.0.1.x gate remains open until an
   authorized initialized receiver generates the advertisement while
   preserving original Type110.
   The lab uses canonical UUIDs to distinguish primary and secondary displays
   across identity loading and capability serialization. The offline
   [observer](../status/current.md#campaign-55--offline-receiver-diagnostics)
   tracks process and topology changes independently of receiver state.
   The [integration decision](../status/current.md#campaign-56--receiver-integration-decision)
   requires a supported receiver contract and an initialized bench comparison
   of stock, augmented and restored receiver-owned display information.
   The stock server-info builder now executes in the offline ARMv7 guest.
   Augmentation and target CFLite serialization pass with the genuine primary
   descriptor supplied by the lab. The stock sessionless `/info` endpoint
   returns a binary plist without `displays`. The session-backed display producer
   and authenticated `/info` path remain open (issue
   [#60](https://github.com/bmreyes25/ClarityLink/issues/60)). The published
   0.0.4.2 transport portability checkpoint remains verified. Capability, SETUP,
   transport, security, and ingress work remain partial or deferred.
   Campaign 64's host and API17 build results do not establish a receiver
   callsite, Honda descriptor schema, accepted capability, or production
   compatibility. The policy-allowed API17 emulator-runner revision scheduled
   a real hosted job, which stopped before emulator execution because the
   workflow installed build-tools 35.0.0 while test APK builders selected
   36.1.0. The workflow now selects 35.0.0. Offline CI exposed stale CL-R0
   hashes for updated authoritative docs; the existing integrity record is
   refreshed. Verify both fixes in the next hosted run. Protected-baseline
   public-safety zero-job failures remain unexplained.
   **Integration order:** merge PR #210 into `main` after its normal review and
   protected checks; then retarget PR #213 to the resulting `main` and resolve
   any conflicts with a new reviewed commit. Run exact-head checks on #213 before
   considering its merge. Do not merge #213 into the still-unmerged stack base
   as a substitute for consolidating #210 first.
   Campaign 69 corrects Campaign 68's overly restrictive conclusion by
   implementing geometry serialization without assuming Honda has a
   preexisting Type111 constructor. Production acceptance still requires a
   legitimate version-matched JMCS boundary for initialized session/primary
   inputs, accepted capability, publication and same-session withdrawal.
   Campaign 68 remains the historical record of that integration question;
   see [Campaign 69](../../step-reports/CL-T111-ACTIVE-RECEIVER-ENGINEERING-69.md).
4. **Genuine Type111 media delivery — Blocked.**
   The original JMCS same-session admission, authentication, and media contract
   remain unverified (issue
   [#59](https://github.com/bmreyes25/ClarityLink/issues/59)). Continue
   after the preceding receiver milestones meet their acceptance criteria.
5. **Complete receiver-to-renderer integration — In Review.**
   PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) is open and
   awaits independent review; PR [#213](https://github.com/bmreyes25/ClarityLink/pull/213)
   carries the continuing integration work, including CL-T111-INTEGRATION-61B's
   project-owned Type111 provider/transport transaction coordination. Its
   connected lab coverage uses synthetic authority and loopback sockets. Read
   each PR for exact-head checks. Synthetic media is not genuine end-to-end
   delivery.
6. **Physical Honda integration, warning preservation, and restoration — Deferred and gated.**
   No vehicle operation is authorized. Revisit only after technical and
   qualified safety review, exact owner approval, warning-priority evidence,
   and independent restoration evidence (issue
   [#63](https://github.com/bmreyes25/ClarityLink/issues/63)).
7. **Final display sizing and optimization — Deferred.**
   Refine only after a compatible independent window and real media path are
   established.

## Acceptance sequence

Keep production gates in order. Run independent [laboratory work](dependency-map.md)
on ownership, transport, decoding and recovery while the receiver contract is
pending. A later lab result cannot close an earlier production gate.

Sequence: **0.0.1.x** advertisement, **0.0.2.x** capability negotiation,
**0.0.3.x** SETUP, **0.0.4.x** transport, **0.0.5.x** stream security, **0.0.6.x**
receiver-owned media ingress, **0.0.7.x** receiver integration, **0.0.8.x**
offline verification, **0.0.9.x** stabilization, and **0.1.0.0** offline release
candidate. The decoder and display compatibility checks remain in the
[next action](../status/next-action.md#later-decoder-and-display-gates).

## Historical CL-MASTER-01 — end-to-end Type111 Honda integration program

> This historical plan preserves its original evidence gates and decisions for provenance. Its campaign ordering and next actions are not current. Current project state lives in [current status](../status/current.md), [integration readiness](../status/integration-readiness.md), and this roadmap's milestone sequence.

> **PRIMARY GOAL: iPhone-origin Type111 secondary CarPlay video on factory Display 1, simultaneous with normal Type110 on Display 0.** Canonical statement and traceability matrix: [primary goal](../project/primary-goal.md). It takes precedence over any ambiguous wording below.

**Owner objective:** determine whether genuine, simultaneous Apple CarPlay can remain normal on the 2018 Honda Clarity factory center display while genuine iPhone-provided secondary CarPlay video, carried on Type111, appears in the cluster Navigation area, without compromising factory instruments, warnings, Navigation ownership, or restoration.

**Project status:** the objective is not yet established as feasible. The lab result is not a Honda integration. The master plan is a sequence of evidence gates, not vehicle authorization. `safeForHonda() == false`.

## Canonical records

- [Finish-line contract F1–F13](finish-line-definition.md)
- [Master dependency graph](master-dependency-graph.md)
- [Campaign acceptance gates](milestone-acceptance-gates.md)
- [Evidence ledger](../status/evidence-ledger.md)
- [Campaign issue index](../status/campaign-issues.md)
- [Integration readiness](../status/integration-readiness.md)
- [Public/private evidence boundary](../security/public-private-evidence-boundary.md)
- [Vehicle safety gates](../security/vehicle-safety-gates.md)
- [Campaign tracker issues](../status/campaign-issues.md) (ten canonical campaign issues)
- [Reference-library status](../research/cl-master-01-reference-status.md) (existing CL-R13-A work is in PR #53; do not duplicate it)

## Phase plan

| Phase | Campaign / objective | State and exit condition |
|---|---|---|
| 0 — Establish current state | Record repository, current main, dirty worktrees, open PRs, protections, and published versus local-only evidence. | **Recorded for this plan:** main base `c30a385455449b3c1d7b5cc65bb74c88c694b7f8`; current PRs #53, #52, #19, #7; no issues existed at discovery. Active source worktree `cl-r4-reliability-completion` was left untouched with private untracked research preserved. |
| 1 — Define finish line | Specify F1–F13, proof class and non-equivalent evidence. | **Done in plan:** [finish-line contract](finish-line-definition.md). No F-item is passed for Honda. |
| 2 — Reconcile evidence | Link R4–R13, R10A/B/C, R11-A, R12-B/C/D/E, 43P, 43T0, HondaHack, and private evidence classes with claim limits. | **Partial:** [ledger](../status/evidence-ledger.md) links public evidence and open PRs. CL-R11-A and R12-B/C/D/E require report-level reconciliation; private archive recovery is not verified. |
| 3 — REA / xcertplay references | Pin tools/source, describe Codex/JADX/JDK/Ghidra setup, protocol paths, security and GPL-3.0 boundaries. | **In progress in PR #53:** no duplicate research campaign; close that existing work and review. See [reference status](../research/cl-master-01-reference-status.md). |
| 4 — HondaHack reconstruction | CL-HH-06, offline and sanitized architecture map. | **Not started.** Requires lawful offline source/artifact and private/public boundary. No vehicle or installed-package changes. |
| 5 — Factory Android architecture | CL-SYS-01, bounded ownership, process/Binder/native/display and risk maps from authorized preserved artifacts. | **Not started.** Static analysis only until separately scoped authorization. |
| 6 — Restore API17 lab | CL-R12-F original scenario, timing, controlled A/B, ten reconnects and remaining failure matrix. | **Partial, PR #52 merged:** exact-head API17 runtime, Offline CI, and CodeQL passed; the controlled performance comparison missed its declared gates and full reliability criteria remain incomplete. See [runtime plan](../development/api17-runtime-recovery.md). |
| 7 — Authenticated bench Type111 | CL-REC-01, independent legitimate receiver and a separately authorized live-iPhone session. | **Blocked pending separate scope and approval.** It does not prove Honda compatibility. |
| 8 — Establish Honda contracts | CL-IF-01 receiver session/SETUP and cluster admission/geometry/warnings/restore. | **Blocked / critical path.** Any unsupported or ambiguous boundary means NO-GO. |
| 9 — Gated read-only observations | CL-OBS-01 only for a precise unresolved question that private offline artifacts cannot answer. | **Blocked / not authorized.** Exact allowlist, independent review, and separate owner approval required. |
| 10 — Integration implementation | CL-INT-01 final integration remains gated; CL-INT-04 is the next offline/API17 withdrawal milestone under issue #62. | **Offline CL-INT-04 may proceed under merged CL-POLICY-02. Honda/vehicle integration remains blocked** until contracts, lab gates, separate authorization, and safety review pass. No speculative firmware, Xposed, or private Binder replay. |
| 11 — Vehicle acceptance | CL-VT-01 future conditional acceptance against F1–F13. | **Not authorized.** Requires reversible procedure, exact approval, independent safety review, and parked-only stop criteria. |
| 12 — Alternative architecture | CL-REL-01 if a required stock interface is unsupported or target acceptance is NO-GO. | **Conditional.** Explain tradeoffs; do not call a separate receiver/external display the original finish line. |
| 13 — GitHub documentation system | Keep public-safe source of truth, issue links, reports, status, provenance and reproducibility. | **This PR supplies the initial structure.** Update status only with evidence; do not rewrite historical decisions/approvals. |
| 14 — GitHub tracking | One issue per planned campaign unless an equivalent issue exists. | **Complete:** ten canonical issues #55–#64 are linked in the [campaign issue index](../status/campaign-issues.md). |
| 15 — Execution discipline | Read instructions, roadmap, issue, dependencies; define acceptance; evidence; verify; update ledger/status; commit/push/PR; report. | **Required for every subsequent campaign.** Do not repeat completed research or bypass review. |
| 16 — Verify plan | Check dependency order, safety consistency, evidence classes, links, JSON, health, whitespace, secret/private artifact boundary, independent reviews. | **Pre-publication validation is required.** No historical approval is manufactured. |
| 17 — Publish | Feature branch from current main, exact remote SHA, PR, CI/CodeQL/review state and links verified. | **PR #54 is open** from the recorded main SHA; verify required checks and review state before considering publication complete. Do not merge or auto-merge; leave open if required review is unavailable. |

## Current evidence and blockers

### Kickoff repository snapshot

- Repository: `bmreyes25/ClarityLink`; current `origin/main` fetched and recorded at `c30a385455449b3c1d7b5cc65bb74c88c694b7f8`.
- The active source worktree was `cl-r4-reliability-completion`, branch `cl-r4-reliability-completion`, HEAD `6e92d40d5cd884f76035442d9e85215e532a218f`. Its initial status had two untracked private research items and no ahead/behind count against its tracking branch; those files and the checkout were preserved unchanged. Other campaign worktrees were not incorporated.
- Roadmap work is isolated on `docs/cl-master-01-type111-program`, created clean from the recorded `origin/main` SHA. No historical branch was merged or rewritten.
- GitHub had open PRs #53, #52, #19 and #7, and no issues at discovery. PR #53 checks passed with no approval; PR #52 had an Offline CI failure while its API17 smoke and CodeQL checks passed. Other PRs were left untouched.
- `main` has an active ruleset named **Protection is key**: deletion and non-fast-forward updates are blocked, and `offline-tests` plus `CodeQL` are required. The configured approving-review count is zero; this does not waive the project rule against self-merging safety-sensitive work or the independent review required by campaign workflow.

The [CL-R4/R7 API17 lab](../status/current.md) demonstrates the synthetic pipeline only. The bounded Honda static record identifies a main Type110 path and no supported Type111 delegation or arbitrary-frame Display 1 contract in the reviewed paths. The separate PlayPort observation is a saved third-party lab result, not Honda proof. PR #92's host-owned lease/fail-safe, PR #94's Type111 ingest, and PR #97's ingest hardening are merged synthetic/offline work; none establishes Honda behavior or iPhone-origin video in ClarityLink. CL-R12-F remains partial after PR #52 merged: its performance comparison missed declared gates. CL-R13-A / PR #53 remains open with passing checks and no approval recorded.

Critical blockers:

1. An authorized, versioned Honda receiver contract for same-session Type111 admission, security/session ownership, config, transport and revocation.
2. A supported, authorized Honda Display 1 frame-admission contract including physical geometry, Navigation ownership, warning priority, withdrawal, host failure and restoration.
3. Full, reproducible API17 runtime/performance acceptance and exact-head CI.
4. Independent review and separate owner authorization for any bench-iPhone or vehicle activity.
5. Verified encrypted private evidence backup/recovery; this document makes no such claim.

## Next authorized offline milestone

**CL-INT-04 — autonomous host-owned Display 1 withdrawal**, tracked under existing issue [#62](https://github.com/bmreyes25/ClarityLink/issues/62). This follows merged policy PR #91 and reuses merged fail-safe, Type111 ingest, and error-handling infrastructure from PRs #92, #94, and #97. Implement and verify:

1. Host-owned timer/lease expiry and Display 1 withdrawal without producer `tick()`.
2. Producer-process death handling and stale-generation fencing.
3. Type110 independence during Display 1 withdrawal and restart.
4. Safe host restart and teardown with accurate cleanup-failure reporting.
5. Actual Android API 17 emulator runtime verification of expiry, process death, restart, teardown, and recovery.

Keep this stage offline, synthetic, and fail-closed. Do not use Honda/ADB, a vehicle, firmware, or a connected iPhone. Keep `safeForHonda() == false`; do not claim Honda compatibility, OEM authorization, iPhone-origin Type111 handling, or physical Display 1 output. CL-INT-04 is a withdrawal prerequisite, not completion of the primary goal.

## Public-safe campaign report standard

Every campaign report states: objective; baseline; sources/versions; method; findings; evidence class; receipts; limits; security implications; public/private boundary; decision; blockers; next task; acceptance criteria; commit and PR. Public-source publication never includes Honda firmware/APKs, raw decompilation, private addresses or hook recipes, vehicle captures/identifiers, certificates/keys, credentials, private research bundles, or sensitive machine configuration.
