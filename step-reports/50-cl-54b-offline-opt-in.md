# CL-54B explicit offline opt-in hardening

Date: 2026-11-30
Task: `CL-REPO-CONSOLIDATION-19`
Status: offline synthetic model only

## Change

The native `/info` augmentation helper now requires an explicit synthetic Type111 policy in `CLDisplayProfile`. Zero-initialized profiles are disabled. Unknown policy values fail closed. No runtime-enabled policy is defined, and this setting does not represent receiver authorization or target compatibility.

This recovers the unique opt-in hardening from the closed, stale PR #161 as a small change on current `main`. Unverified receiver claims and historical fixture identifiers from that branch were not carried forward.

## Verification

- Host CoreFoundation and synthetic API17/ARMv7 harnesses cover disabled-by-default, explicit synthetic opt-in, and invalid policy rejection.
- Repository-wide safety and behavior checks are run on the exact checkpoint; no Honda, ADB, firmware, phone, or vehicle operation is authorized or performed.

## Boundary

`safeForHonda() == false`. `HONDA_TYPE111_NOT_PROVEN` and `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED` remain in force. The helper remains offline-only until an independently authorized receiver contract and reviewed runtime adapter exist.
