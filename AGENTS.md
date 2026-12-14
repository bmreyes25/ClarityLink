# ClarityLink engineering workflow

Work in short cycles: **build → test → measure → learn → iterate**. Offline
engineering is the default; a car session always has a separate, explicit
scope and readiness check.

## Work freely offline

Codex may inspect archived evidence, develop tools and prototypes, run
synthetic/emulator tests, investigate failures, revise experiments, and publish
tested public-safe changes without asking again. Keep raw or derived Honda
evidence, identifiers, credentials, keys, firmware, and private captures out of
public Git. Preserve existing worktrees and unrelated changes.

For each experiment, state briefly:

`QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION`

Measure whether the method answers the question. Command or test counts alone
are not success. Do not repeat a campaign when its evidence source cannot
provide the missing datum.

## Three risk levels

- **Level 1 — Routine:** offline engineering, analysis of existing evidence,
  synthetic/emulator work, and an unchanged fixed diagnostic procedure. Live
  Level 1 still needs one current owner-approved session scope, exact target
  binding, and readiness confirmation. Do not repeat confirmation at every
  unchanged phase.
- **Level 2 — Controlled diagnostic:** new unprivileged commands, justified
  privileged metadata reads, or ordinary operation of an existing HondaHack
  UI. State expected evidence, side effects, stop conditions, and restoration;
  obtain proportionate technical review and one session-level owner approval.
  Group compatible actions under that approval. A new or materially different
  action needs new scope approval. Privilege must be justified from evidence;
  intended read-only data does not make `su` zero-write.
- **Level 3 — High risk:** receiver/runtime injection or patching, display
  ownership changes, firmware or persistent changes, and actions that could
  affect factory warnings or controls. Require suitable technical and safety
  review, exact owner approval, and independent recovery evidence. Do not
  trigger warnings, transmit CAN/control messages, or test while driving.

If a method is unjustified, block that method and continue independent offline
work. Do not turn an engineering uncertainty into a blanket project blocker.
Stop a live operation on a real hazard, identity mismatch, privilege surprise,
or behavior outside its approved scope.

## Vehicle session basics

Before live diagnostics, present the experiment name, question, exact actions,
expected data, known risks, stop conditions, and restoration route. Ask once:
**“Is the Honda ready for this experiment?”** The owner chooses YES, NOT YET,
or CANCEL. YES confirms stationary Park, parking brake, owner present, the
reviewed power state, no abnormal warnings, and normal factory displays. Use
only an already authorized endpoint and exact target identity. Do not scan,
select another device, retry by changing transport, escalate privilege, or
expand scope. Stop on abnormal vehicle behavior. Preserve raw evidence
privately; cleanup and notification must say whether ordinary power-off is
appropriate. Never automatically start another experiment.

`safeForHonda()` remains `false`; it is a deployment gate, not a veto on
authorized offline engineering or a properly approved diagnostic. Deployment
still requires its separate evidence and review.

## Verification and publication

Run focused tests while developing. Before a coherent public milestone, run
the relevant broader regression, privacy/security, source-integrity, and
repository checks. Do not weaken a test or claim a check ran when it did not.
Documentation-only work does not need the full suite unless a genuine
integrity dependency requires it.

Review the exact public diff and stage only its explicit files. Never publish
private or uncertain material, push directly to protected `main`, force-push,
or auto-merge safety-sensitive policy, receiver, authentication, warning,
vehicle-control, or `safeForHonda()` changes. Verify the published commit and
PR checks. Keep old campaign approvals and evidence immutable; they do not
authorize a new session.

Technical review should match risk and can cover one coherent change set.
Claude/ECC review is used when useful or required by the experiment; never
invent a review. AI review is not qualified vehicle-safety certification.
Use concise closeout: what we tried, what happened, what we learned, what
remains unknown, and the next experiment. Include commit/PR and relevant test
results without repeating audits that do not change the decision.

## Engineering direction and GitHub task lifecycle

Keep one coherent development direction. Minimize branches, worktrees, roadmaps,
tools, and reports. Reuse existing code before adding components. Do not add a
simulator, framework, management system, or research campaign unless it resolves
a specific open engineering question. Apply this loop: question the requirement,
remove unnecessary steps, simplify, shorten the feedback loop, then automate
only when automation helps.

Build and verify meaningful behavior before writing extensive documentation.
A research task must produce an engineering decision, implementation, or
falsifiable experiment. Record the result briefly; command, report, and test
counts are not progress measures.

Genuine iPhone-origin Type111 media delivered through ClarityLink is the
principal product milestone. Synthetic fixtures support implementation and
regression checks; they do not establish genuine receiver behavior, Honda
compatibility, or physical display output. Preserve factory Type110 and all
security, privacy, authentication, warning-priority, restoration, and vehicle
safety requirements.

A blocked merge, reviewer, or live dependency must not stop independent offline
work. State the specific dependency, continue unblocked engineering within the active assignment.

## One active engineering owner

For software experiments include implementation and test between method and observation.

Astra, Gemini and Claude follow this file. Only one agent may modify the
project, including private experiments, unless the owner explicitly approves
parallel work. Assign one primary owner per task. Queue subsequent assignments
until handoff. Astra coordinates integration and acceptance, Gemini qualifies
ordinary runtime behavior and Claude challenges architectural assumptions.

Fetch origin before editing. Check the exact PR head and base, registered
worktrees, all task reservations, staged, unstaged and untracked files and
the latest issue handoff. Resolve competing ownership before writing. Start
from the verified remote checkpoint. Also read docs/status/next-action.md
and the relevant architecture and acceptance records. Plan one bounded cycle
with accepted and target versions, missing evidence, existing components,
proposed changes, tests, success criteria, commit boundaries and next decision.

Commit each coherent verified change and immediately publish it through the
guarded workflow. Compare local, remote branch and PR head SHAs, monitor
checks and correct failures. End each checkpoint with synchronized status.
Preserve unfinished work explicitly as incomplete.

Before switching agents, record a handoff on the tracking issue or PR.
Include owner, assignment, start and end commits, branch and verified remote
SHA, diff link, tests, skips, failures, hosted state, findings, rejected
alternatives, precise dependency, accepted and target versions, next action
and owner, private archive labels, local-only work, worktree and guard state.
Keep sensitive locations in the private index. Release ownership before the
next agent begins. Never infer acceptance from a deadline or a lab result.

GitHub Issues and Project #2 are the task source of truth. At task start, read
this file, README.md, docs/status/current.md, the master roadmap, and the
relevant existing issue. Reuse an issue and a clean existing feature worktree
when possible. Confirm the intended baseline and milestone, begin an exact file
scope with tools/task_worktree_guard.py, and set the project item to In
Progress when implementation actually begins.

During work, keep scope focused, update meaningful status or blockers, and
avoid duplicate issues, branches, worktrees, and management scripts. Keep
blockers concrete and actionable.

At a meaningful milestone, run the focused checks and the relevant broader
security, privacy, integrity, and repository checks. Review and stage only the
explicit public-safe diff. Commit and publish through the guarded PR workflow;
never push directly to protected main. Update the existing issue and Project
#2 item, link the commit, PR, and evidence, update the roadmap and current status
when project state changes, and update README only for material public progress.
Verify the remote result.

Close a task by reconciling its implementation, commit and GitHub status. Mark
verified acceptance Done, published review work In Review, actionable work
Ready, and specific dependencies Blocked; use Backlog or Deferred for future
or intentionally postponed work. Preserve useful unfinished changes and
history in a verified USB recovery archive before using the supported task
recovery workflow or removing a worktree. Finish the task reservation, remove
only redundant checkouts after verifying preservation, and leave retained
checkouts clean. Do not claim a task is closed while an external dependency is
unresolved. After verifying that history is in main, its replacement, or a
verified USB archive, delete merged or superseded branches when no active PR
or task depends on them. Do not keep unique historical branches active
indefinitely.
