# CL-T111-FRAMEWORK-26 — AIDL reconstruction result

**Outcome:** The pinned Andromeda AIDL reconstruction pipeline ran against existing, curated Honda smali. It produced a validated private interface inventory, but found no Android Binder seam that can own or delegate Type111 negotiation or video frames. No vehicle-connected action occurred. `safeForHonda() == false`, `HONDA_TYPE111_NOT_PROVEN`, and `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED` remain unchanged.

## Execution record

**QUESTION →** Can the archived Android service interfaces provide an evidenced Type111 integration boundary?

**METHOD →** Verified `librick/ic1101` at [`441db5e2b8cd069c0bfea0ab240c7e1781b4c295`](https://github.com/librick/ic1101/tree/441db5e2b8cd069c0bfea0ab240c7e1781b4c295); its `aidl-rebuilder` is MIT-licensed and requires Python 3.13+ with PyYAML at runtime. Downloaded only its source, license, README, and project/lock metadata into a private task directory. Reviewed the Python source for subprocess, installer, or system-mutation behavior; none was present. Executed the upstream parser in a task-isolated virtual environment against already reconstructed smali for the CarPlay, CarPlay service, and external-display application/framework components. No APK/JAR was decompiled again.

The tool's documented input is reconstructed smali. Its upstream interface pairing zips independently sorted Stub and Proxy file lists, which can associate different interfaces. The first output was retained privately as invalid diagnostic output and excluded from conclusions. A small private adapter paired by interface stem and Stub descriptor while reusing the pinned parser, transformers, and YAML writers. It emitted 14 paired interfaces and 8 parcelable definitions.

**OBSERVATION →** Six focused private checks passed: interface identity and Stub/Proxy pairing; Proxy signatures against Stub transaction constants; method signatures against application call sites; parcelable field serialization order against each `writeToParcel` body; parcelable source presence; and the reviewed service surface containing no Type111 method identifiers or common frame-transfer types. The parser recovered 140 methods across the 14 interfaces. Existing JADX/interface audits already named the service and callback families, so no new Binder interface family was discovered. The structured method signatures, transaction constants, and parcel serialization sequences are new machine-checked artifacts, retained privately with their source inputs and tool revision.

**CONCLUSION →** The Java/Binder layer covers application and phone state, callbacks, navigation/UI coordination, and external-display controls. The relevant display APIs do not expose a decoded-frame or Surface handoff. No recovered Binder method supplies a native CarPlay SETUP request/response, authenticated session authority, or independent stream lifecycle. Existing static native analysis assigns AirPlay request dispatch, SETUP, response serialization, and stock media to `jmcs`/its native proxy. Thus Binder compatibility work can support coexistence, but cannot supply the missing Type111 negotiation path. This is a conclusion about the reviewed archived build, not proof about every Honda software revision or runtime behavior.

**NEXT ACTION →** Obtain an independently authorized, version-matched receiver architecture or a documented receiver-owned session extension contract. The immediate runtime evidence proposal below is useful only to confirm initialized-session Java service activation; it cannot establish Type111 authority.

## Service map summary

| Component group | Interface role | Existing consumer | ClarityLink relevance | Evidence confidence |
|---|---|---|---|---|
| CarPlay application service | App/phone state, callbacks, call/audio and UI/navigation coordination | Factory CarPlay and navigation applications; internal service clients | Coexistence and lifecycle observations only; no Type111 session handoff | High for archived smali/API; runtime authorization not established |
| External display AP service | LVDS/display status, meter/channel data, diagnostics and callbacks | External display output service and factory framework clients | Helps identify display-control ownership; does not accept independent video frames | High for archived smali/API; live ownership not revalidated |
| External display output service | Factory-owned display rendering and UI lifecycle | Factory external display process | Establishes an existing presentation owner to preserve; no usable Binder frame endpoint found | High for archived service source; runtime arbitration not established |
| Native CarPlay receiver and proxy | AirPlay request/SETUP dispatch, response serialization, stock media and callback routing | Factory receiver process | Missing negotiation/session boundary; requires receiver-owned contract or an authorized compatible receiver architecture | High for static archived native analysis; no Type111 runtime proof |

The exact reconstructed interfaces, transaction codes, parcel layouts, source paths, and hashes remain in private storage, not this public report. No undocumented service transaction was invoked.

## Historical ADB receipt recovery

The bounded search of existing ClarityLab campaign records, preserved CL-GH-05/CL-FACTORY/CL-HONDA evidence, relevant worktrees, and targeted local Codex/Claude research paths did not locate the original November 6–7 command receipts or complete evidence bundles. Available historical reports support these distinctions:

- **Root identity:** a September 25 run card and Step 24 record `/system/xbin/su -c id` returning UID/GID 0. This proves that identity check only.
- **Privileged reads:** the September 25 records describe successful, fixed process observations and selected storage reads. These are separate observations; root identity does not prove each read's side effects.
- **Ordinary shell failures:** Step 40E records UID 2000 and denied maps/smaps/fd reads; `pidof` was unavailable and process lookup used `ps | grep '[j]mcs'`.
- **Unsupported operations:** `process_vm_readv` returned ENOSYS and USB monitor support was absent.
- **Session state:** September observations are not evidence that every command ran during initialized CarPlay. The November command-level outcomes and connection states remain unverified.

No old collector was reopened or run. No claim is made that `su -c` is zero-write.

## Smallest useful new runtime observation proposal — not executed

- **Question:** During normal initialized CarPlay on the exact installed profile, are the already-known CarPlay, Navigation, and External Display Android services actively bound as the static service map predicts?
- **Existing evidence and gap:** Static APK/ODEX/smali and prior service audits establish service relationships; earlier process inventories do not provide a paired, state-conditioned binding snapshot. The missing datum is whether those Java service bindings are active in the initialized state. This does not address native Type111 authority.
- **Observation:** One bounded `dumpsys activity services` capture filtered locally to the named CarPlay/Navigation/External Display service records; compare against an inactive baseline only if that baseline is already available in the same approved session. Do not issue Binder calls or inspect process memory.
- **Expected result:** Either an active binding/client graph matching the archived declarations, or an explicit unavailable/denied result. A match raises confidence in Java lifecycle/coexistence mapping only.
- **Privilege:** Start unprivileged (UID 2000); root is not justified for this observation. If output is denied or incomplete, record that result and stop.
- **Private output:** local restricted campaign evidence directory; retain raw output privately and publish only a sanitized count/relationship summary.
- **Stop and restoration:** exact target mismatch, unexpected output growth, abnormal vehicle behavior, or any request to escalate privilege ends the observation. No service changes occur. Confirm factory CarPlay/center display operation and normal display state after ordinary phone disconnect; do not automatically start another experiment.
- **Authorization state:** Not approved or run by this task. A future vehicle session requires the project's risk review and one session-level owner readiness confirmation.

## Source and retention

- Reference: `librick/ic1101`, commit `441db5e2b8cd069c0bfea0ab240c7e1781b4c295`, MIT; only `aidl-rebuilder` source, README, license, and Python project metadata were downloaded.
- Private reconstruction inputs: existing archived/deodexed Honda smali for four relevant app packages and two shared API libraries. No unrelated package was decompiled.
- Private outputs: corrected YAML interface/parcelable inventory, paired adapter, test script, and the upstream mismatched diagnostic output. They remain outside Git with private Honda inputs.
- No third-party code or Honda interface definitions were copied into ClarityLink. No temporary cloned repository was created; the minimal source copy is retained privately to reproduce this analysis.

## Implementation and verification

No production source changed: the recovered Binder declarations do not justify a Type111 compatibility adapter, API17 service operation, native ABI binding, or authority delegation. Private focused validation: **6 passed**. Full repository suite not run; no shared production code changed. No receiver operation or vehicle session was attempted.
