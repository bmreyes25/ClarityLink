# Project status guide

This directory is the entrypoint for current project state.

| Question | Authoritative document |
|---|---|
| What is true now? | [Current status](current.md) |
| What blocks the goal? | [Active blockers](blockers.md) |
| What is the next engineering task? | [Next action](next-action.md) |
| What is the one active project roadmap? | [Master roadmap](../roadmap/claritylink-master-plan.md) |
| What did the December 15 consolidation audit find? | [Consolidation report](consolidation-reset.md) |
| Is target integration ready? | [Integration readiness](integration-readiness.md) |
| What has each capability actually demonstrated? | [Capability matrix](capabilities.md) and [evidence ledger](evidence-ledger.md) |

Phase 1 adds navigation-only secondary-display support while preserving factory Type110. The existing ClarityLink media engine is reused; an authorized Type111 source and supported display presentation remain unverified boundaries. Read the [architecture overview](../architecture/overview.md) and [current roadmap](../roadmap/claritylink-master-plan.md) for component boundaries and acceptance.

Historical records under `step-reports/`, `research/`, and the root-level rolling logs preserve the evidence and decisions made at the time. The legacy `milestones.json`, CL-MASTER-01 plan, root `ROADMAP.md`, `PROJECT_STATE.md`, and `NEXT_ACTION.md` are not current instructions. Do not use old milestone numbers to reopen completed work or replace the current roadmap.

Safety remains fail-closed: no vehicle operation is authorized by these documents and `safeForHonda() == false`.

## Historical evidence labels

Some historical reports use labels such as **Merged and verified**, **Synthetic lab PASS**, and **API17 runtime PASS** for a specific change or bounded laboratory run. Those labels do not establish genuine Honda Type111 playback or Display 1 output. **Honda receiver NO-GO** and **Honda display NO-GO** record unresolved integration gates. Current vehicle integration remains **NOT AUTHORIZED**; consult the current status, blockers, and next-action documents above for the active state.
