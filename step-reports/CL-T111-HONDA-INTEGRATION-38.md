# CL-T111-HONDA-INTEGRATION-38 — Display, decoder, recovery, and stream contract

## Execution record

**Question →** What supported Honda display path can accept independent Type111 pixels, what can the current adapter safely guarantee, and which receiver/decoder/recovery prerequisites are actually established?

**Method →** Reviewed existing sanitized display and safe-area reports, inspected the preserved Honda ExternalDisplayOutService APK/ODEX/framework artifacts on USB, ran provider and receiver tests, rebuilt and executed the integrated API 17 ARMv7 lab, compared existing backup-copy hashes, and checked the existing decoder-coexistence probe and its evaluator. No vehicle, live ADB, firmware-update, install, or display operation was performed.

**Observation →** The factory ExternalDisplayOutService owns its WindowManager roots and internal View lifecycle. Reviewed public/control Binder surfaces did not expose an arbitrary frame or Surface sink. AOSP/API 17 supports `Presentation`, but Honda application-window admission, warning order, and physical safe geometry remain unproven. The receiver now carries negotiated dimensions and refuses provider binding unless dimensions match the admitted active stream. The emulator verified persistent provider delivery, stream recreation, EOS, and immediate display-removal withdrawal. Existing physical test records prove two standalone NVIDIA decoders emitted frames concurrently but do not prove sustained Type111 or factory-CarPlay coexistence.

**Conclusion →** The campaign improved the existing host and receiver contract without inventing a Mitsubishi API. Honda-specific admission, a supported caller-authorized video endpoint, physical viewport/transform, warning precedence, and independent recovery remain gates. `safeForHonda() == false`; `GENUINE_MEDIA_SOURCE_UNAVAILABLE`.

**Next action →** Prepare a read-only exact-unit `dumpsys display` / `dumpsys window` observation under a separate Level 2 session approval and technical review. Do not attempt third-party Presentation ownership until an OEM admission/warning/geometry contract and independently verified recovery route exist.

## Findings

See [`research/display/honda-integration-38-findings.md`](../research/display/honda-integration-38-findings.md) for the evidence matrix and the exact Honda observation gap. The detailed proprietary source locations, file hashes, and raw notes remain on USB outside public Git.

- The preserved ExternalDisplayOutService implementation creates bottom, main, and interrupt roots and inserts factory Views through WindowManager. It registers with related AP services for status and navigation control. Its exported service `onBind` returns null. The reviewed AP Binder APIs are control/data interfaces for semantic state; no `Surface`, pixel buffer, H.264 or decoded-frame method was found. `InterfaceWindow` View helpers are static in-process methods, not a cross-process handoff.
- Separate interrupt and main roots establish distinct host layers; they do not establish warning precedence over another app or a safe hide/restore contract.
- Android API 17 contains standard secondary-display APIs. The matching Honda WindowManager and display-policy sources needed to conclude ordinary-app admission were not available. `Presentation` remains a candidate, not a proven Honda route.
- Existing read-only observations establish a full 800×480 logical Display 1 canvas that corresponds to factory navigation content. Physical indicators absent from the Android capture show that this frame is not the full cluster image. The actual map rectangle, mask/crop, transform, and safe region remain unknown.

## Implementation and stream contract

The existing `SecondaryDisplayHost` now registers a `DisplayManager.DisplayListener` for its selected display. Removal or any selected-display change invalidates that host's evidence and dismisses the Presentation. A late callback from a withdrawn generation is ignored. Surface loss is forwarded to the existing receiver owner; the Presentation borrows the Surface and does not assume native ownership. The host never silently selects a replacement display. Production admission still fails closed when Honda policy, warning visibility, or geometry is unknown.

`ReceiverGeneration::StreamConfig` now owns width/height for an admitted stream. `0×0` means no negotiated format is available; a half-specified or over-limit format is rejected. `AuthorizedMediaProvider::bind` requires the current admitted stream ID, session generation, active stream generation, and exact receiver-owned dimensions. A format change requires receiver stream teardown and re-SETUP with a higher stream generation. Rebinding removes only queued units for that stream; stale units cannot bind to the new configuration. Provider counters are synchronized. JNI ingress retains one provider per receiver, serializes provider creation/submission with disconnect/release, and rejects ingress once receiver teardown starts. Synthetic authority remains available only through explicit lab paths; production authentication remains unavailable/fail-closed.

The format is receiver-owned once SETUP receives it, but the current real Honda negotiation/transport does not yet populate this format contract. The emulator path supplies explicit synthetic SETUP dimensions. This resolves caller/provider consistency and stale-binding behavior; it does not establish that genuine Type111 dimensions have been negotiated from an iPhone.

## API 17 ARMv7 runtime evidence

The final API17 ARMv7 APK was built, signed, and verified on USB. On the preserved Android 4.2.2/API 17 Dalvik emulator, the integrated receiver/provider/MediaCodec test reported:

- Type110 32×32 fixture: 4 initial access units, 3 initial Surface submissions.
- Type111 64×64 fixture: 2 initial access units, 1 initial Surface submission; a recreated Type111 stream used generation 2 and rejected delayed generation-1 binding.
- Persistent provider identity across repeated JNI submissions and Type111 recreation; caller-format mismatch rejected; secondary decoder failure did not stop Type110; EOS and native cleanup passed.
- Sustained 60.029-second deterministic dual-stream provider run: 1,455 access units and 1,455 Surface submissions per stream; aggregate 48.476 access units/s; p95 submission latency 42.194 ms for Type110 and 44.039 ms for Type111.
- Display removal test: `secondarySurface=null; primarySurface=valid` after the synthetic emulator overlay was removed.

These counts are Surface submissions/output callbacks inside the emulator. They do not prove panel scanout, Honda admission, physical geometry, warning priority, Tegra performance, or production media. The fixtures are synthetic and are not genuine CarPlay media. The test APK was uninstalled and the preserved emulator was stopped.

## Tegra 3 decoder and coexistence reconciliation

The existing September 25 physical receipt is preliminary positive evidence: two `OMX.Nvidia.h264.decode` instances operated concurrently and each emitted 28 of 30 expected 800×480 fixture frames in about 1.97 seconds; both reported EOS and their resources were released. The strict all-30 criterion remained incomplete. Factory CarPlay was disconnected during the decoder run. Normal CarPlay picture, audio, and voice behavior was checked after returning to the ordinary session, not concurrently with those two decoders.

Therefore:

- Standalone concurrent decoder allocation and actual frame output: **observed for one short fixture**.
- Sustained concurrent Tegra decoding: **not established**.
- An extra decoder while factory CarPlay remains active: **not established**.
- Genuine Type110 + Type111 CarPlay coexistence: **not established**.

The existing `research/probes/carplay-coexistence` service probe is a more relevant candidate than repeating the previous foreground probe: it is designed for a bounded 60-second background-safe secondary decode while human-observing factory CarPlay and voice. Its evaluator's 15 focused tests passed in the existing campaign evidence. It can evaluate that specific decoder/CarPlay question after review and a separately approved parked run; it cannot establish iPhone Type111 negotiation or a Honda display handoff. This campaign did not install or execute that probe on the vehicle.

## Recovery readiness

The USB archive contains original boot and recovery images, whole-device NOR image, system/vendor and Honda configuration archives, userdata archives, partition inventories, and receiver/library copies. Offline SHA-256 comparisons of the original and verified archive copies matched for six recovery artifacts. This is copy-integrity evidence only. It does not prove the copies are restorable or independently recover the exact unit.

No boot-independent restoration route has been exercised or proven. A usable route if JMCS fails, a route if Android fails, dependencies needed to reconstruct the original install, and an authorized manufacturer restoration procedure remain unknown. A normal software-update path is not accepted as recovery evidence. No restoration simulation requiring an install payload was attempted; no physical unit was changed. Integration readiness remains blocked on independent recovery evidence.

## Next physical observation proposal — not authorized or executed

**Question:** While the exact stock receiver is showing factory Navigation, what logical displays and WindowManager-owned roots are active, and which display is assigned to the factory roots?

**Method:** In one stationary, owner-present, separately approved Level 2 session, bind only to the owner's already authorized ADB serial and first verify the expected Clarity/MY16ADA/VCM30T30/firmware identity. Run bounded, read-only `getprop` identity checks, `dumpsys display`, and `dumpsys window` (no `su`, enumeration, retries, installs, or display calls). Retain only bounded output in private USB research; redact unit identifiers from any public report.

**Expected evidence:** Display IDs, logical dimensions/state, window owner package/UID, window type, display assignment, and factory root names while navigation is active. This can refine display ownership and identity but cannot prove ordinary-app admission, warning priority, or physical safe geometry.

**Side effects/risks:** Read-only system load and private diagnostic output; no view/window change is requested. Stop immediately on target/build mismatch, unexpected privilege prompt, abnormal warning/display behavior, timeout, or output-bound violation. Leave factory Navigation and all displays as found; no restoration action is required beyond ending the reads. Ordinary vehicle power-off remains the owner's decision.

**Review and approval:** Obtain proportionate technical review and one current session-level owner YES before execution. No approval is currently recorded. Any subsequent Presentation attempt is a different, higher-risk action and requires OEM contract evidence, safety review, independent recovery, exact target binding, and separate owner approval.

## Verification checklist

- [x] Actual Honda display/AP boundary reviewed from preserved Honda artifacts.
- [x] Public-safe findings matrix added; proprietary analysis remains on USB outside Git.
- [x] Existing `SecondaryDisplayHost` updated for display removal/change and generation-fenced withdrawal.
- [x] Receiver-owned negotiated format contract and provider binding checks implemented.
- [x] Native provider, receiver lifecycle, and concurrent teardown tests passed.
- [x] Final API17 ARMv7 build passed; integrated 60-second provider runtime passed.
- [x] Final APK synthetic display-removal withdrawal passed; package removed; emulator stopped.
- [x] Original/verified recovery archive copies hash-match; restoration capability remains unproven.
- [x] Existing physical decoder evidence reconciled; no physical test rerun.
- [x] Existing coexistence evaluator evidence reviewed; no vehicle execution.
- [x] Full configured repository suite passed on the source snapshot before final report additions.
- [ ] Rerun full suite after the final API17 sustained-runtime evidence change and finish source/public-safety/repository-health checks.
- [ ] Review exact public diff, publish through the guarded workflow, verify remote SHA and PR base.
- [ ] Finish task reservation and USB postflight.

## External status and decisions

- Genuine source: `GENUINE_MEDIA_SOURCE_UNAVAILABLE`.
- `safeForHonda()`: false; no vehicle action or physical installation performed.
- Independent technical review: none submitted on PR #191 or #192 at the start of this campaign. This author review is not independent review or vehicle-safety certification.
- Hosted workflow run `47554632679` (`CL-R12 API 17 runtime recovery`) ended `startup_failure` at the same timestamp it started and GitHub returned zero jobs. The workflow requests the standard `ubuntu-22.04` runner; the run failed before runner/job execution, so it does not report an application test failure. GitHub's accessible run/job APIs do not expose whether this was runner provisioning, billing/quota, or another account/service prerequisite. No repository-owned failure is demonstrated; do not weaken checks or buy resources.
- No product/design decision was made without owner input. The read-only observation above is a proposal only and was not authorized or executed.
