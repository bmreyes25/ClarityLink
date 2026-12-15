# Current status — 2026-12-14

This is the authoritative current project status. The [master roadmap](../roadmap/claritylink-master-plan.md) holds project milestones; [next action](next-action.md) holds the receiver work order.

## Honda comparison and independent recovery

[The Civic comparison](../research/civicaltscreen-compatibility.md) strengthens the case for a fixed navigation view. The renderer can report safe-region clipping through fit and crop transforms. Aperture visibility stays unknown without a supplied clip. Logical density is diagnostic only.

A configuration change reproduced a blocked queue observer during secondary decoder shutdown. The provider now retires the binding under lock and closes the decoder outside that lock. A regression checks that queued primary work survives and the replacement generation can start. This covers configuration failure, not arbitrary reentry into the receiver. Host fixtures and API17 tests do not establish vehicle compatibility.

The API17 ARMv7 synthetic pair submitted 821 frames per stream over 60 seconds and retained primary decoding after withdrawal. Explicit lab readiness events fixed stale startup. Two test package removals passed. Optional layout editing stays emulator-only. Vehicle concurrency and permanent installation remain unqualified.

## Civic source port — offline and incomplete

[CL-T111-CIVIC-QUALIFICATION](../../step-reports/CL-T111-CIVIC-QUALIFICATION.md) records the owner's one-time authorization to port the full CivicAltScreen tree on a new local branch. The port includes native JMCS negotiation/decryption, Clarity `externaldisplay` Xposed MediaCodec host and CarPlay metadata hooks, overlay renderer, wrapper/deploy/restore scripts, and an optional persistence script. Native ARMv7 and API17 Xposed builds passed; a synthetic `/info` generator smoke preserved a supplied primary descriptor and failed closed when it was missing. Clarity symbol names, display service callbacks, and page IDs were confirmed against archived Clarity artifacts. The display profile remains disabled until measured aperture/safe area and a valid session-backed primary descriptor are available. The API17 software-emulator media test still fails: six 640×400 secondary access units produced one Surface submission while six 800×480 primary access units produced none. No Clarity hardware, iPhone, live JMCS, or physical output was tested. The owner reports written author permission, but exact public redistribution terms remain unreviewed; keep the branch local. **0.0.1.16 remains accepted; `safeForHonda() == false`.**

An independent archived Clarity decoder-capacity probe had earlier reported 28/30 800×480 frames on each of two NVIDIA decoders at 15 fps with CarPlay disconnected. It used small test Surfaces and did not exercise the integrated Type111/provider/display path; the two results remain separate.

## Offline secondary configuration

A lab caller can now construct and validate a geometry-bearing descriptor without a receiver or peer. Host and ARMv7 fixtures exercise ownership and release. Registration still requires the current initialized owner and accepted capability. The candidate never enters receiver state. **0.0.1.16 remains accepted.** The next .17 input is a versioned field definition with an authoritative geometry mapping and validation cases.

## December 14 engineering consolidation

[December 14–20 sprint board](https://github.com/bmreyes25/ClarityLink/issues/62#issuecomment-7716610525).
Lab registration now rejects a missing primary UUID key. Validation keeps a borrowed secondary alive until the callback returns, including withdrawal during validation. Ending a session during revalidation or construction rejects the stale result and releases temporary objects. These tests exercise serialized callbacks only. Neither authoritative configuration nor initialized session access has been demonstrated.

**Accepted version 0.0.1.16.** The isolated ARM lab now boots with built-in networking and Binder protocol 7. The unchanged application reached worker startup. The [evidence record](../architecture/receiver-advertisement-inputs.md#december-14-evidence-and-limits) separates this from session ownership. [Reproduction instructions](../../tests/jmcs/arm_lab/README.md) cover the retained kernel workspace.

The native lab encoder preserves duplicate and capability errors. API17 decoders drain output under input pressure within a deadline. Synthetic warning withdrawal remains fail-closed on the platform. D8 consumes one class archive per build, including on paths containing spaces. The [owner procedure](owner-display-check.md) is prepared only. No vehicle connection or deployment.

## Campaign 82

[A3 — integration unavailable in current evidence](../architecture/receiver-advertisement-inputs.md#campaign-82--initialized-jmcs-boundary).
The archived comparison confirms isolated offline editability. No initialized owner contract was identified. Version 0.0.1.16 remains accepted. No adapter or factory run.

## [Campaign 81](next-action.md)

Architecture A retains JMCS and factory primary ownership, following the
Audi MHI2Q division of responsibilities. Architecture C demonstrated
session-scoped /info selection and byte-exact primary-only restoration
on API 17 ARMv7. No factory publication or physical output verified.
Accepted **0.0.1.16**, `safeForHonda() == false`.

## [Campaign 80](next-action.md)

Primary control continued after secondary failure and live native withdrawal
in the same ARMv7 development session. Both builds passed 25 degraded and
25 withdrawal cycles. Dynamic receiver advertisement remains unverified.
Next qualify an authorized display and publication contract for 0.0.1.17–19.
Architecture A remains preferred. C6 is blocked. Accepted **0.0.1.16**,
`safeForHonda() == false`.

## [Campaign 79](next-action.md)

Architecture C now owns native lab display state through Kotlin receiver
shutdown. API 17 ARMv7 debug and release each passed 50 dual cycles and
eight recovery cases. C6 still needs an authorized provider. Architecture A
remains preferred. Authoritative descriptor semantics, legitimate owner
integration and receiver-generated output remain open for 0.0.1.17–19.
Accepted **0.0.1.16**, `safeForHonda() == false`.

## [Campaign 78](next-action.md)

Architecture C coordinated control, timing and screen startup on the
Android 4.2.2 ARMv7 guest. Debug and release each passed 50 cycles and
five rollback cases. Authorized connectivity remains open at C6. No
authenticated media or deployment. Architecture A remains preferred,
accepted version **0.0.1.16**, `safeForHonda() == false`.

## [Campaign 77](next-action.md)

All 60 adapted PlayPort protocol sources compiled against API 17.
The ARM guest passed 12 TCP screen and UDP timing listener cycles.
Architecture C is authorized for offline feasibility only. Genuine Type111
and factory integration remain open at **0.0.1.16**.

## [Earlier receiver strategy decision](next-action.md)

The full PlayPort protocol module compiled on the host. API 17 compilation
reported errors in 15 files. Independent receiver ownership remains outside
the factory session requirement. Further isolated portability work is paused.

## Campaign 76 — [ARM producer to Dalvik](next-action.md)

A single API 17 ARMv7 process now passes the lab response from native code
through JNI to the portable plist and framing codecs. All 570 splits passed.
JMCS invocation and genuine Type111 remain open at **0.0.1.16**.
`safeForHonda() == false`.

## Campaign 75 — [software-only receiver components](next-action.md)

Three unmodified PlayPort sources ran on Android 4.2.2 ARMv7. The guest
framed the host native response and recovered its exact body at all 558
split points. JMCS never invoked this code. Version **0.0.1.16** remains
accepted and `safeForHonda() == false`.

## Campaign 74 — [JMCS integration blocked](next-action.md)

The reviewed configuration can change primary fields only. No supported
input lets JMCS consume an additional display or select a contributed reply.
No adapter was built. Steps 2–4 remain open at **0.0.1.16**.

## Campaign 73 — [receiver publication and shutdown](../../step-reports/CL-T111-RECEIVER-LIFECYCLE-INTEGRATION-73.md)

A host PlayPort development build invoked ClarityLink in the receiver process.
A loopback client verified three contributed responses and primary-only
restoration. The unmodified build loaded the library without invoking it.
The two new callbacks are development code. JMCS integration and genuine
iPhone behavior remain open at **0.0.1.16**. `safeForHonda() == false`.

## Campaign 72 — [receiver lifecycle integration](../../step-reports/CL-T111-RECEIVER-INTEGRATION-72.md)

The native bridge now revokes a prepared parent even before serialization.
A PlayPort control connection exercised close-only cleanup of a synthetic
child. An unrelated close left it pending. An OPTIONS-only flush also fired
the apparent SETUP completion callback, so that signal cannot enable media.
Host and API17 ARMv7 tests passed. No reviewed interface supplies the same
operation under JMCS. **0.0.1.16** remains accepted and `safeForHonda() == false`.

## Campaign 71 — [native receiver response assembly](../../step-reports/CL-T111-ASTRA-RECEIVER-ENGINEERING-71.md)

The lab owner can now prepare a separate server-info response with a
generation-bound frame rate and preserve the original for fallback. Host
binary plist display checks and the Android API17 ARMv7 companion pass.
Genuine receiver compatibility and publication remain open at **0.0.1.16**.

## CL-T111-FACTORY-RECEIVER-INTEGRATION-70 — service-boundary feasibility

**QUESTION →** Can the reviewed CarPlay and Mitsubishi ExternalDisplay
services connect newly authored Type111 behavior to the original JMCS-owned
CarPlay session?

**METHOD →** Reconciled the prior source-backed Binder, display-host, JMCS
proxy, and receiver-layer audits against the exact Steps 2–4 ownership needs
and the pinned Audi/Škoda extension responsibilities. No runtime Binder call,
vehicle, phone, or private archive access.

**OBSERVATION →** CarPlayApService exposes app/phone/UI/display coordination,
not a JMCS session handle or mutable pre-serialization `/info`/SETUP callback.
ExternalDisplayApService exposes display controls, not receiver ownership or
frame admission. ExternalDisplayOutService owns its windows but has no
external Binder endpoint (`onBind()` returns null). The existing
`libcarplay_proxy` screen registration is a singleton stock callback record,
not an additive extension API. Existing ClarityLink code implements the
secondary producer responsibilities but is not invoked by initialized JMCS.

**CONCLUSION →** The examined service/Binder route cannot supply same-session
Type111 integration, so no adapter was implemented against an invented or
synthetic contract. This closes that specific route, not the possibility of a
future authorized receiver contribution interface. Audi/Škoda support the
ownership pattern—extend inside the original receiver's lifecycle—but their
QNX ABI and hooks are not portable to JMCS. See the [Campaign 70
decision](../../step-reports/CL-T111-FACTORY-RECEIVER-INTEGRATION-70.md).
Version remains **0.0.1.16**; `safeForHonda() == false`.

**NEXT ACTION →** Require a concrete version-matched, authorized JMCS
contribution contract that provides live session/generation and primary state,
accepted capability, pre-serialization advertisement contribution and
withdrawal, and child teardown. Then build a small adapter around existing
state/advertisement code. Another ordinary service or lifecycle capture would
not establish that API. Display admission remains separately unresolved.

## CL-T111-ACTIVE-RECEIVER-ENGINEERING-69 — geometry-bearing Type111 candidate

**QUESTION →** Can we implement a general secondary-display geometry
responsibility with evidence already in the repo and pinned comparative
sources, without treating an existing Honda Type111 constructor as a
prerequisite or claiming JMCS compatibility?

**METHOD →** Extend the existing `receiver_display_state` lab builder and
validator. Use only its already validated physical, logical, and presentation
geometry to construct a secondary descriptor with physical dimensions, one
logical ViewArea, and a nested SafeArea. Preserve the existing session,
capability, generation, primary-ownership, withdrawal, and cleanup boundaries.
Run focused host CoreFoundation ASan/UBSan checks and strict API17 ARMv7
compilation plus synthetic callback execution.

**OBSERVATION →** The new builder serializes and revalidates those fields and
the nested retaining array through the existing advertisement copy path. Host
and API17/ARM tests pass, including a non-full-frame 80,40,640,400 SafeArea and
zero fixture ownership errors. The first ARM run exhausted the preexisting
100,000-instruction budget after the nested callback work increased runtime;
isolating the lab entry showed successful completion at 145,097 instructions.
The test budget was raised to 500,000 and the focused suite then passed.
The entire `tests/jmcs/native` directory also passed (**14 passed, 2 skipped**);
the skips are environment-gated API17 x86 preload and ARM target runtime runs.
The updated companion DSO/ELF contract also builds. A fresh API17 ARM AVD
attempt stopped before guest execution because installed Emulator 37.2.12
does not support ARM CPU architecture under QEMU2 and reports the classic
engine deprecated; this campaign has no new DSO runtime result.
Pinned comparative Audi/Škoda code and the existing host model support this
representation, but do not establish the Honda production schema or the
initialized JMCS connection.

**CONCLUSION →** This is new independently authored, protocol-informed
laboratory functionality within Step 2. It demonstrates that a Honda
preexisting Type111 constructor is not required to develop the candidate
functionality. It does not satisfy production Step 2 or Steps 3–4. Accepted
version remains **0.0.1.16**; `safeForHonda() == false`. See the [Campaign 69
report](../../step-reports/CL-T111-ACTIVE-RECEIVER-ENGINEERING-69.md).

**NEXT ACTION →** Reuse this geometry construction in the future only behind
an authorized JMCS owner/publication boundary. The remaining Step 2 production
work is Honda compatibility and acceptance; Step 3 still lacks a demonstrated
legitimate initialized-session integration point, and Step 4 requires genuine
receiver output plus positive and negative acceptance evidence. No vehicle or
installed receiver was accessed or modified.

## CL-T111-RECEIVER-EXTENSION-68 — superseded feasibility decision

**QUESTION →** Does the completed lab producer leave a concrete Step 2
responsibility that can be implemented from legitimate inputs, or an
authorized initialized-JMCS boundary for Steps 3–4?

**METHOD →** Reviewed the existing owner and advertisement code contracts,
Campaign 66 Audi/Škoda comparison, Campaign 67 API17 ARM runtime, receiver
input specification, and bounded Campaign 54 authorized-interface review.
Offline review only; no code, vehicle, receiver, connected phone, or private
artifact was accessed.

**OBSERVATION →** The project-owned state already covers primary preservation,
secondary identity/role, distinct geometry, capability and generation gates,
validation, withdrawal, and cleanup. The producer executes as a lab path.
The pinned Audi/Škoda architecture confirms the value of adding a secondary
contribution under original receiver ownership, but its hooks and QNX ABI do
not transfer to Honda. No documented/authorized version-matched JMCS API or
call site supplies the live session and primary, accepted capability,
descriptor rules, serialization hook, and withdrawal notifications.

**CONCLUSION →** No independent code change is justified from current inputs.
Steps 2 production acceptance and 3–4 remain blocked on that exact receiver
contract; the lab producer remains production-disabled. Campaign 68 records
the bounded decision in the [report](../../step-reports/CL-T111-RECEIVER-EXTENSION-68.md).
No additional ordinary Honda diagnostic artifact would change it.
Accepted version remains **0.0.1.16**; `safeForHonda() == false`.

**NEXT ACTION →** If an authorized version-matched source/API contract becomes
available, implement the smallest adapter around the existing state and
advertisement path and verify its primary-preserving negative controls before
claiming integration. No routine vehicle capture, broad firmware inventory,
or repeat lab-producer run is scheduled.

## CL-T111-NATIVE-PRODUCER-RUNTIME-67 — compiled producer execution

**QUESTION →** Does the API17 ARMv7 companion execute the complete project-
owned lab producer and lifecycle as a built shared library?

**METHOD →** Reuse the existing ARM CF fixture and link its producer-only test
entry against the generated shared object. Run the ARM PIE probe on the
existing Android 4.2.2/API17 ARM AVD after checking its API and ABI.

**OBSERVATION →** The first run raised SIGILL. Disassembly traced this to
compiler-generated NEON instructions, which the AVD's ARMv7 CPU does not
advertise. The existing ELF attributes specified VFPv3-D16, so the NEON build
flag was unnecessary. After selecting VFPv3-D16, the compiled DSO executed
initialization, four-field lab descriptor construction, advertisement with
primary preservation, accepted-capability withdrawal rejection, explicit
withdrawal, stale-generation rejection after replacement, session cleanup,
and `dlclose`. The test ended with zero owned fixture allocations/errors.

**CONCLUSION →** The complete project-owned lab producer now executes from the
built API17 ARM shared library. The reusable tests and limited lab result are
in the [Campaign 67 report](../../step-reports/CL-T111-NATIVE-PRODUCER-RUNTIME-67.md).
This does not establish original JMCS output or production descriptor rules;
**0.0.1.16 remains the latest accepted checkpoint** and production integration
remains open. `safeForHonda() == false`.

**NEXT ACTION →** No further independent lab experiment materially advances
production feasibility. Keep the producer production-disabled; only resume
integration when an authorized initialized-receiver interface supplies
primary/session ownership, accepted capability, descriptor semantics, and
publication/withdrawal hooks. No vehicle or factory software was accessed.

## CL-T111-MIB2-COMPARATIVE-ENGINEERING-66 — factory receiver comparison

**QUESTION →** Which responsibilities of the Audi `dio_manager` secondary-
display extension are general receiver work, and what can ClarityLink implement
and test on Android API 17 without importing QNX or Audi internals?

**OBSERVATION →** Pinned Audi source documents an independent Type111 producer
inside the existing CarPlay receiver process, a preflighted `/info` advert,
accepted-feature handling, secondary-only SETUP/teardown, and separate platform
display integration. ClarityLink already owns the session-state model,
primary-preserving copy, capability/generation gates, withdrawal, transport
model and downstream display host. It lacked a concrete in-project descriptor
creator and a native-companion build containing that producer path.

**IMPLEMENTATION →** Commit [`8991a56`](https://github.com/bmreyes25/ClarityLink/commit/8991a56997a73c1677b4ad2c3bc7b76a3174706b)
adds a policy-gated lab descriptor producer inside the existing receiver state
and tests it through the existing advertisement path. Campaign 66 also adds
those existing display/advertisement C entry points to the guarded API17 ARMv7
shared-object build. The comparative matrix pins four source repositories and
separates developer vehicle reports, community reports, build/runtime evidence
and target-specific assumptions. See the [campaign report](../../step-reports/CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md).

**LIMIT →** The descriptor is a project lab format. It does not establish a
Honda descriptor schema, initialized JMCS integration, production capability
acceptance, genuine receiver-generated advertisement or iPhone acceptance.
Audi QNX ARMv7 evidence does not establish Android Bionic/API17 compatibility;
ClarityLink's API17 build checks are separate. Production `.17` remains open,
and **0.0.1.16 remains the latest accepted numerical checkpoint**. The
independent Clusters host project declares no license at its pinned revision;
Campaign 66 copied no third-party source. `safeForHonda() == false`.

**NEXT ACTION →** Continue offline work only where it advances the existing
project-owned receiver producer or its API17 companion. Connect it to a receiver
only through a documented/authorized interface that supplies the real primary,
same-session accepted state, production descriptor rules and withdrawal
notifications. No vehicle operation is authorized.

## CL-T111-UPSTREAM-BUILD-65 — receiver-side advertisement engineering

**QUESTION →** Which authoritative receiver inputs are needed to construct,
publish, and withdraw a secondary Navigation descriptor, and does an authorized
development interface make those inputs available?

**METHOD →** Reconcile the existing JMCS source/runtime findings, display
observations, comparative 43P evidence, authorized development records, and the
Campaign 63–64 project-owned factory/state interfaces. The consolidated
[receiver input specification](../architecture/receiver-advertisement-inputs.md)
is the implementation reference.

**OBSERVATION →** Step 1 reconciled the preserved Honda data and identified the
production receiver inputs that remain unavailable. Campaign 66 confirmed that
the existing project-owned lifecycle can support an explicit lab-only
constructor; comparative Audi data is not Honda authority. No authorized Honda
descriptor schema or initialized-session call-site contract is present.

**CONCLUSION →** The input specification is complete as a bounded statement of
known and unavailable inputs, not as production protocol semantics. Step 1 is
published at development checkpoint **0.0.1.16**. Preserve the historical
0.0.1.15 evidence iteration. The lab-only factory now exists, but production
Steps 2–4 remain unaccepted: no Honda schema, initialized receiver integration,
or receiver-generated advertisement is established.

**NEXT ACTION →** Keep the lab producer reusable and production-disabled.
Obtain only the exact version-matched initialized-receiver contract if an
authorized development source becomes available: primary/session inputs,
accepted-capability source, descriptor construction/validation, publication and
withdrawal call points. Do not repeat broad artifact inventories or sessionless
`/info` experiments. Version mapping and step status are recorded in the input
specification. `safeForHonda() == false`; offline only.

## CL-T111-UPSTREAM-IMPLEMENTATION-64 — receiver-owned display lifecycle (offline implementation)

**QUESTION →** Can the project implement the receiver-owned display state and advertisement lifecycle behind Campaign 63's interface without guessing Honda descriptor fields or sourcing unauthorized receiver internals?

**METHOD →** Reuse `info_augmentation`'s exact-session factory/validator and reference-preserving copy path. Add one project-owned C state owner for primary-only initialization, separate supported/accepted capability masks, physical/logical/presentation geometry, one receiver-owned secondary descriptor, withdrawal, session termination, and stale-generation fencing. Build native lifecycle and CoreFoundation sanitizer coverage, compile ARMv7/API17, pin an isolated Python test environment, and diagnose the hosted runtime workflow against repository Actions policy.

**OBSERVATION →** CoreFoundation state and descriptor-factory tests pass under AddressSanitizer/UBSan. Independent review findings in profile bounds, callback reentrancy/ownership, capability revocation, and primary-array membership were corrected. The Campaign 63 C symbol and public layouts remain stable; the owner-context path uses a new symbol and retains original primary descriptors. No Honda wire fields are assigned. `tools/build_r7b_host.sh` passes. The API17 ARMv7 Unicorn test links both native translation units and the test-only EABI helper; it passes with NDK r23c. The full local suite passes **2,930 tests, 29 skips, 68 subtests**, plus three self-locator smoke tests and simulator checks. Reproducible isolated Python dependencies, `actionlint`, repository health, public-safety (**1,726 tracked files**), source discovery (**0 ignored source candidates**), and whitespace checks pass. Hosted run [48947907226](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907226) passed the authentic Android 4.2.2/API 17 x86 emulator scenario, with `CL_R12_API17_RUNTIME_PASS` and a 26-file bounded receipt [artifact](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907226/artifacts/16605359007). This is CL-R12 laboratory runtime evidence only, not receiver/JMCS integration. Hosted [Offline CI run 48947907297](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907297) passed its complete regression job on commit `9a2d240`; hosted [CodeQL run 48947907235](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907235) passed all five language jobs. The two hosted Offline CI defects were reproduced and fixed: first the ARM link omitted `receiver_display_state.c`, then NDK 27's compiler-generated `__aeabi_memclr8` lacked a freestanding test helper. The test harness now supplies that helper without weakening the compile, ELF, or Unicorn assertions. The earlier API17 runner action pin/build-tools mismatch and stale CL-R0 hashes are corrected. The older v2.38 selected-action policy mismatch remains a candidate cause, not a proven cause, of earlier zero-job R12 runs. The protected-baseline public-safety workflow still has repeated zero-job `startup_failure`s (latest reviewed run 47905945906); its selected checkout action is allowed, and no repository-controlled cause was established. Owner follow-up is to inspect repository/organization Actions policy and startup logs for that exact run. The two historical safety findings remain reconciled: the all-interface socket CodeQL alert is marked fixed, and the debuggable APK review thread is resolved; no open CodeQL alerts were reported. No version-matched receiver source, authorized descriptor schema, supplier factory implementation, or initialized receiver advertisement input is present.

**CONCLUSION →** The project-owned state, ownership, geometry validation and lifecycle are implemented for the existing owner-factory seam. The factory can fail closed on absent construction/validation callbacks and retains all Campaign 63 generation/eligibility checks. This establishes compile and lab behavior only; it does not establish JMCS invocation, Honda capability acceptance, production Type111 fields, or a receiver-generated advertisement. Display geometry observations remain separate: Android displays 0 and 1 are 800×480; EDID preferred timing is 1280×720 at 60 Hz; a reported factory measurement is 174×104 mm; historical local configuration is 153×92 mm. None establishes negotiated Type111 geometry.

**NEXT ACTION →** Keep the receiver implementation blocked only on the concrete supplier input: an authorized version-matched initialized-session interface with descriptor schema, construction, and withdrawal semantics. Preserve 0.0.1.x as incomplete until an authorized receiver emits and serializes the secondary advertisement with original Type110 preserved. Separately, the repository owner should inspect organization/repository Actions startup policy and logs for public-safety run 47905945906, which failed before scheduling any job. `safeForHonda() == false`; no vehicle or installed receiver operation occurred.

## CL-T111-INTEGRATION-61B — Type111 transaction coordination (ECC recheck passed)

**QUESTION →** Can the existing JMCS SETUP transaction and `AuthorizedMediaProvider` own one coherent Type111 child lifecycle, including response delivery, peer admission, parent revocation, rollback, and stale generations?

**METHOD →** A project-owned setup adapter delegates the existing provider prepare/commit/enable/withdraw callbacks and owns the matching generation-bound transport transaction. A connected synthetic lab test exercises secondary-only and Type110-plus-Type111 cases, replacement and stale generations, delivery rollback, peer rejection/admission, terminal parent revocation, decoder-factory reentrancy, and bind during blocked teardown. It uses modeled authority and loopback sockets only.

**OBSERVATION →** `tools/build_r7b_host.sh`, `authorized_media_provider_test`, the strict bridge harness, the strict transport harness, public-safety, repository-health, source-discovery, and `git diff --check` pass. A failed stage leaves a preexisting receiver-owned Type111 stream intact. A bind attempted during receiver teardown returns before the decoder close completes. Parent revocation from the peer-authorizer callback leaves the transport empty and closes the accepted descriptor. Decoder creation can call back into provider state without holding the provider mutex. The full `tools/run_tests.sh` runner could not start locally because `pytest` is not installed.

**CONCLUSION →** The offline adapter coordinates provider and transport lifecycle under one project-owned transaction context. Its peer-authorizer is an authority boundary contract; the lab uses synthetic modeled authority. This does not establish JMCS integration, production peer authentication, genuine iPhone media, Honda compatibility, or physical display output.

**NEXT ACTION →** After guarded publication on PR #213, verify exact-head Offline CI and CodeQL, then record the remote result on issue #62. `safeForHonda() == false`; no vehicle session or Honda-specific evidence is part of this milestone.

## Campaign 63 — receiver-owned `/info` descriptor handoff (offline interface candidate)

**QUESTION →** Can the existing session-copy boundary preserve a supplier-owned secondary descriptor without rebuilding its fields from a synthetic UUID or guessed geometry?

**METHOD →** Add a separate owner-factory copy entry point. It calls a mandatory owner validator to establish eligibility before asking the owner to construct an owned descriptor for the exact live generation. It then checks the live session and accepted capability around construction and final validation, appends the descriptor unchanged after the original primary entries, and releases the factory's owned reference on every outcome. Existing synthetic candidate behavior remains behind its existing explicit synthetic policy.

**OBSERVATION →** The host CoreFoundation harness verifies the factory is gated on eligibility, primary reference preservation, descriptor identity and field-count preservation, direct alias rejection, invalid descriptor/config rejection, capability rejection, stale generation during construction, withdrawal during final validation, and a subsequent fresh generation. `pytest` is unavailable in this workspace; the harness was compiled and run directly with Clang. No JMCS source/API contract or Honda secondary descriptor acceptance is established. Phone-side `altScreen`/`viewAreas` proposal evidence is not Honda capability acceptance; descriptor geometry and the physical navigation aperture remain unresolved.

**CONCLUSION →** This is a project-owned upstream interface candidate only. The receiver owner must establish eligibility before construction and validate role, distinct identity and geometry, current configuration/session generation, and accepted capability. The reviewed binary does not call it, and it grants no production authority.

**NEXT ACTION →** Review the exact change and focused harness, then publish through the existing guarded PR workflow if accepted. `safeForHonda() == false`; no vehicle, receiver binary, connected iPhone, or private evidence was used.

## Campaign 60 — source integration direction

The reviewed JMCS binary has a single primary-screen callback, constructs one primary display descriptor in the examined `/info` path, and skips Type111 in the examined SETUP path. That establishes missing implementation in this build; it does not establish that a legitimately rebuilt JMCS cannot add it. The selected direction is a small source-level JMCS adapter that keeps the receiver as sole owner of authentication, Type110, session lifetime, and protocol security, then calls the existing ClarityLink companion at `/info`, accepted Type111 SETUP, media handoff, and parent teardown.

The project-owned native pieces are already in place: generation-checked display ownership, whole-request SETUP transaction/rollback, independent generation-bound transport, and Type111-only provider/decoder lifecycle. The new bounded runtime experiment loaded the synthetic companion in two fresh Android 4.2.2 / API17 ARMv7 shell processes using the preserved ARM guest. It validates native process initialization on the target ABI. It does not call JMCS, receive a receiver-owned session, grant protocol authority, or establish iPhone acceptance. The first binary built without the project ARMv7 softfp/VFP flags faulted with `Illegal instruction`; the correctly targeted rebuild passed, and the exact first faulting instruction was not captured.

The missing step is now an authorized Honda/Mitsubishi receiver source build or licensed integrator package that can add these call sites and provide version-matched display and Type111 protocol semantics. This is a concrete source-integration dependency rather than evidence of impossibility. No additional filesystem collection can supply that source authority. Questions for the integrator are in [Campaign 60 closeout](../../step-reports/CL-T111-DECISIVE-INTEGRATION-60.md). `safeForHonda() == false`; the installed receiver remains unchanged.

Existing Honda decoder evidence shows two NVIDIA H.264 decoder instances each produced 28/30 frames when CarPlay was disconnected. This demonstrates basic concurrent decoder capacity. Coexistence with the factory Type110 decoder and live CarPlay remains unverified.

## Campaign 59 — first receiver feasibility result

The recovered init service stanza includes a service environment mechanism. Android 4.2 loader behavior allows a non-secure service to load a library through LD_PRELOAD. This is a technically possible loading route for an authorized receiver build. It does not establish a supported callback ABI or access to receiver-owned display state. Existing startup research recovers init, process, configuration and native receiver setup. After startup, reviewed Android app service interfaces expose app/device controls and the display service exposes LVDS, meter, channel, status and interrupt controls. Their reviewed Binder interfaces carry no authenticated JMCS session, display descriptor or video surface. Inside JMCS, session setup reaches the screen setup and server-info producer. Static analysis finds the session delegate is replaced as a whole, the factory screen callback is singleton, and Type111 is skipped in the reviewed SETUP path. This describes the examined binary path, not intent or all receiver states. No supported external registration or companion callback was found. A supplier-supported build or source-level integration point that passes the live primary descriptor, accepted feature state and session lifetime remains necessary.

The companion reduces implementation work only after this boundary is supplied. It can validate a borrowed owner view and produce a candidate synchronously, with no session-owning worker. It cannot find the owner view, prove accepted authentication, or connect its output to JMCS. The implementation has not eliminated the receiver integration problem.

Campaign 58's first-principles experiment found that equal foreign arrays pass the pre-existing builder and that OS file descriptors may be reused across generations. The project-owned companion now checks exact owner-array identity and session generation. The transport returns descriptors only for the matching parent and child generation. It contains no new loader hook and does not authenticate a receiver. See the private feasibility report outside the repository.

The hosted CL-R12 workflow failed to create a runner job on PR and manual dispatch. GitHub returned zero jobs before workflow steps, a suspected platform runner-provisioning failure. The Apple Silicon host also refused both configured API17 ARM and x86 AVD images because their architectures are unsupported by Emulator 37.2.12/QEMU2 here. Local NDK API17 ARM build and Unicorn execution passed. They validate the project-owned companion logic and ELF, not Bionic loading or Android process lifecycle.

## Campaign 58 — session ownership experiments

Keep the receiver responsible for authentication, the primary display, negotiation and response delivery. The project-owned native companion borrows a live view during one serialized call. It has no session store, listener or worker. Its synthetic descriptor contains only type and UUID. The actual receiver must define any required geometry and supply the accepted capability for that generation.

| Question | Method and observation | Decision and next action |
|---|---|---|
| Can the old acceptance flag identify the owner's array? | An equal but foreign array produced a candidate. The new companion rejected it and a stale generation before allocation. Ending the generation inside an append callback discarded the result and balanced ownership. A fresh generation succeeded. | Require the receiver to bind the immutable array and profile to the live generation. Verify this contract on an authorized receiver build. |
| Can a delayed reader identify its socket by descriptor number? | Two successive loopback generations received the same OS descriptor number. The original getter took no identity. The replacement requires both generations. Stale borrows failed and the current reader received a marker after bounded readiness polling. | The owner must serialize use through the final read, never reuse a generation pair and discard borrowed descriptors on withdrawal. Validate real media handoff separately. |

The host calls a separate library. The ARMv7 test executes the contribution against synthetic callbacks and checks a separate API17 ELF with one export and no runtime imports. This does not establish Honda loader support, Android execution or production authority. See [next action](next-action.md) and the [dependency graph](../roadmap/dependency-map.md).

## Campaign 56 — receiver integration decision

Keep the original receiver as the target for 0.0.1.x. The [contract review](../research/cl-if-02a-receiver-contract-discovery.md) and [authority assessment](../../step-reports/cl-54-receiver-compatibility-authority.md) identify no supported external registration mechanism for this build. An internal callback and a lab-supplied display array establish different facts from a supplier-supported integration.

Before another collection, obtain the applicable supplier interface or a supported build with an initialized bench session. It must expose the receiver-owned primary and permit adding a distinct navigation display before the receiver serializes its response. Compare stock, enabled and withdrawn responses within the authorized lifecycle. Require preserved primary identity and properties, exactly one added secondary when enabled, and clean restoration. Keep accepted features, genuine peer SETUP, protected media handoff and physical output as separate gates. A licensed independent or external receiver could exercise the downstream pipeline but would require separate authority and proof of primary continuity.

The host model checks geometry within the advertised display and view. Late secondary conflicts must leave the active primary listener intact and permit a subsequent valid child. These tests cover the project model only. Local API17 checks remain separate from the hosted runtime recovery workflow that failed at startup.

## Campaign 55 — offline receiver diagnostics

Run `python3 tools/receiver_observer.py snapshot.txt events.txt` on private local files in collection order. The observer writes JSON to stdout only. Keep output private. It opens no transport, starts no workers and retains no state after exit. Interrupt to stop. No device cleanup is needed.

Supply one service state, process snapshot or logical display dump per file. For normalized snapshots use an optional offset-aware `Time:` first, then `Pid:` and optional `Uptime:` in seconds. For example, synthetic input

```text
Time: 2025-01-01T01:00:00+01:00
Pid: 42
Uptime: 123
```

produces a process observation at midnight UTC with `pid_changed: null` and uptime 123. Comparisons use input order. A changed PID cannot establish cause. Logical display tuples contain ID, width and height. Normalized event lines use an ISO timestamp without spaces followed by one label from `EVENTS`. Replay also recognizes CarPlay report headers and selected point events in the existing PST phone timeline. It skips ranges and unrecognized lines. Phone summaries remain secondary evidence. Equal timestamp, kind and origin collapse for event lines. Untimed snapshots sort last. Clocks remain uncalibrated.

Campaign 56 adds year-prefixed Android threadtime records. Device-local timestamps without offsets stay in `device_local` with null UTC, in source order. App launch and kill requests do not prove completion. External display log activity does not prove frame admission. Each row references a zero-based input and one-based line. Classification distinguishes summaries and normalized inputs from observations. Change flags are derived comparisons. Supply factory report events only as reviewed normalized lines until a verified export schema exists.

Limits are 32 regular files, 16 MiB per file, 16 KiB per line, 16 displays per snapshot and 2,048 output rows. Rejected inputs return zero-based source indices and exit status 1 while valid files remain usable. The observer discards raw text and process identifiers. It cannot establish device identity, receiver advertisement, frame admission or warning safety.

## Project state

ClarityLink targets a 2018 Honda Clarity. The objective is to preserve factory Type110 CarPlay on the center display while the original JMCS session supports a legitimate, independent Type111 navigation video stream for the instrument cluster. The Android path is the existing media provider, ReceiverGeneration, JNI, NVIDIA MediaCodec, and TextureView, followed by a Clusters-inspired independent Android window. Campaign 47 used Presentation only as its synthetic lab host; it is not the required final host.

Canonical main is `37c43aff9af8dc6c687aff17758774eb1e33bbd2`. PR [#210](https://github.com/bmreyes25/ClarityLink/pull/210) is open and holds the reviewed-base integration candidate. PR [#213](https://github.com/bmreyes25/ClarityLink/pull/213) stacks Campaign 53 recovery and Campaign 54 work on that exact branch. Neither candidate is merged; their implementation and checks are not present on main until GitHub confirms integration.

## What the evidence establishes

- **Original JMCS and native work:** published reports describe offline binary analysis, a stock-pass-through modification prototype, API 17/ARMv7 loading, and an offline callback-to-test-extension demonstration. Main contains a synthetic Type111 transaction/receiver prototype and bounded host-memory raster/lifecycle prototype. `/info` augmentation is disabled for zero-initialized profiles and requires explicit synthetic opt-in. These do not establish an installed JMCS extension contract, genuine session authority, or vehicle execution.
- **AIDL reconstruction (PR #187):** review of the archived Civic service interfaces recovered 140 methods across 14 paired interfaces and found no Binder endpoint for same-session Type111 negotiation or video-frame handoff. This is bounded to the reviewed archived build; it does not prove behavior across versions or runtime arbitration.
- **Campaign 47 media pipeline:** PR #204 records synthetic Type110 and Type111 access units flowing through the persistent provider and ReceiverGeneration, JNI, MediaCodec, and TextureView in an API 17 ARM laboratory. TextureView readback showed fixture content. It does not prove genuine media, Honda Display 1 admission, WindowManager composition, or physical scanout.
- **Campaign 48 withdrawal correction:** PR #204 removes a failure fallback that could close the whole receiver when Type111-only closure was unconfirmed. A native stale-generation regression passed. The intermittent runtime trigger remains unknown, and the added Android failure-path assertion has not run.
- **Separate receiver observation:** genuine iPhone Type111 negotiation was observed with a separate PlayPort receiver. That is not a ClarityLink or Honda JMCS session and does not provide production authentication authority.
- **Clusters reference:** Alex Potter permitted adaptation of relevant alexpotv/Clusters display-host code with attribution. He reports that the Civic instrument cluster independently renders factory warnings over the head-unit video feed. This is developer-reported Civic evidence only; Clarity-specific warning behavior, compatibility, and display ownership remain unverified.
- **Honda hardware:** historical observations identify the target platform and factory receiver process. No genuine Honda Type111 playback or standalone Display 1 video output is established.

## Verification snapshot

This is a historical verification snapshot from main revision `9b445d15a29d82019b5fc06e5c6e7217ca06b13b` on 2026-12-06. It does not verify PR #210 head or the current closeout changes:

- `tools/run_tests.sh`: **2,781 passed, 22 skipped, 65 subtests passed** in 146.11 seconds. Self-locator smoke checks passed 3/3, simulator JavaScript checks passed, and Git whitespace validation passed.
- `tools/check_repo_health.py`: passed with 907 Markdown files, 157 indexed milestone/support reports, zero curated broken links, 102 historical/untracked references excluded from curated link checks, zero unindexed local paths in the inventory, and zero forbidden tracked extensions.
- `tools/check_public_safety.py --all`: passed for 1,641 tracked files.
- `git diff --check`: passed. Canonical main was clean and matched fetched `origin/main` at the recorded code revision.
- `tools/check_source_discovery.py` reported 16 ignored source-like artifacts in the canonical main checkout. Each was reviewed and confirmed to be a local instruction file, a symlink into USB-only private research, or generated/runtime/apktool metadata. The audit intentionally exits nonzero while findings remain; its checks and ignore rules were not weakened. No finding was added to public Git.

The prior exact-head PR #204 verification record lists **2,858 passed, 34 skipped, 68 subtests passed** and zero ignored source discoveries in that candidate worktree; its full suite was not rerun for Campaign 51. A fresh candidate audit at PR #204 head `3c7215e3a66827dc2cd480708f661d0e10f0941c` passed public safety for 1,703 tracked files but found a CL-R0 exact-content digest mismatch for `tools/build_cl_imp_03_apks.sh` and six report-index omissions. Campaign 52 adds all six preserved reports to both indexes. The original CL-R0 digest remains unchanged; commit `0e8e20c` changed the build-tools-version content after the historical review, so that old review is not represented as covering the changed file. PR #200's clean exact head is an ancestor of PR #204; its task reservation was completed through the supported guard and the PR was closed as superseded. Campaign 52's integration branch carries the index corrections and the full compatible stack; its own exact-head checks and review status determine integration readiness.

PR #205 published the README through the normal protected-main PR path and merged at `c52fbdea2d580c4a99eddeb7fb299df53a1c1db0`. PR #206 corrected merged-PR remote verification and merged at `9b445d15a29d82019b5fc06e5c6e7217ca06b13b`. Main's post-merge Offline CI and CodeQL checks passed. The API 17 hosted workflow failed before any job started; this was a runner startup failure, not a source test result.

The retained API 17/ARMv7 toolchain and earlier synthetic runtime evidence remain documented in the [development setup](../getting-started/development-setup.md) and [ARMv7 build report](../../step-reports/43t1-r7b-android-api17-armv7-native-build.md). An optional x86 API 17 rebuild was attempted and deferred: FFmpeg configure split the NDK compiler path at the USB volume's spaces (`/Volumes/ClarityLink USB Drive`). The API 17 x86 compiler wrapper exists. No API 21 substitution was made, and no x86 APK or runtime result is claimed from that attempt.

## Current decision

- Genuine Type111 media through the original JMCS session: **not demonstrated**.
- Standalone Honda Display 1 ownership and restoration: **not established**.
- Vehicle integration: **not authorized**.
- `safeForHonda() == false`.
- No software license has been selected.

Campaign 54 history remains recorded in PR #213 and its verified recovery bundle. The callback and provider work remains useful project-owned groundwork. Campaign 60 establishes the next integration direction: an authorized JMCS source/integrator build must call that groundwork with the real session-owned primary descriptor and accepted Type111 state. The current binary does not expose that source boundary. See [next action](next-action.md), [active blockers](blockers.md), [integration readiness](integration-readiness.md), and the [evidence ledger](evidence-ledger.md).

## Campaign 54: current implementation boundary

The focused offline Type111 lifecycle change adds a parent-generation-checked withdrawal operation to `AuthorizedMediaProvider`. It retires only its Type111 binding, leaves the Type110 binding and provider session active, rejects a stale parent generation, and treats repeated withdrawal as safe. The existing `CLNativeSetupOps`/`HondaSetupBridge` parent-ended callback now composes with that operation in the native integration test. This is an offline project contract exercised with synthetic authority; it is not wired to a Honda event.

The preserved JMCS ELF and proxy identities were rechecked against the recorded hashes. The version-matched Type110 path owns an ephemeral TCP listener and AES-CTR state; its accepted descriptor enters a local `NetSocket` wrapper and its protected body uses the Type110 `streamConnectionID` derivation. These facts do not supply a Type111 accepted identity, independent security inputs, or a transferable authenticated transport. A new project-owned listener now stages an explicit IPv4/ephemeral-port socket per parent/stream generation and owns at most one accepted descriptor. Its adapter implements the existing `CLNativeSetupOps` lifecycle: the original factory delegate and authority validator remain the owners, serialization commit leaves the listener prepared, and only the existing response-delivery callback enables acceptance. Stream or parent withdrawal closes only that adapter's resources. The host test drives the existing `HondaSetupBridge` around this adapter with mocked inputs and a modeled peer-authorizer; the port token is not a CFLite object or an established Honda wire field. The adapter does not bind to recovered JMCS, authenticate a real peer, parse Type111 framing, or hand media to `AuthorizedMediaProvider`. The provider-to-decoder configuration connection still exists only for lab ingress; original JMCS configuration and encoded media have no established handoff.

Capability augmentation and the display-host pipeline remain synthetic or fail-closed. Genuine same-session Type111 identity, independent receiver-owned transport/security, authorized media delivery, and an attachment to JMCS parent teardown remain unresolved. The current experiment performed no vehicle, Honda ADB, or connected-iPhone operation; `safeForHonda() == false`.

Verification for this increment: the focused `honda_setup_provider_integration_test` passes, and the API17/ARMv7 native build succeeds with the pinned NDK r23c toolchain. The public-safety audit passed across tracked files, ignored-source discovery found none, and local repository health checks passed. The stop-publish hook now runs from the Campaign 54 worktree and returns its expected block while these six scoped files are pending (`outside_scope=[]`); the stale Campaign 53 path investigation is closed.

## Versioned engineering record

**Active milestone: 0.0.1.x secondary-display advertisement.** Campaign 54 completes milestones in order, starting with the actual receiver-owned display path. Capability, SETUP, independent transport, security, and provider ingress follow in that order. The deferred provider host experiment and its passing test evidence are archived on the USB drive. The prior verified transport checkpoint remains part of PR #213 history.

- **0.0.0.0 — reproducible baseline:** published Campaign 54 checkpoint `fa0b4b6118c7230340e3d111d4b793d4e73e12e9`. Existing native SETUP/provider integration, generation-owned configuration and decoder handoff, Android decode/render path, and independent display host remain the baseline; genuine JMCS Type111 admission is not established. Next: test the missing display advertisement boundary.
- **0.0.1.0 — initial advertisement helper:** hypothesis: a separately owned candidate can be added without mutating the primary descriptor. The first rollback implementation had a borrowed-array lifetime defect when the server-info dictionary was the original array's sole owner. Independent review identified it; this iteration was superseded before publication. Verification: review exposed the defect. Published SHA: **none**. Next: retain the original array across replacement/rollback in 0.0.1.1.
- **0.0.1.1 — corrected advertisement helper:** the retaining guard fixes rollback ownership. Host tests cover disabled behavior, primary preservation, replacement, serialization, failure rollback, and cleanup. In the private API17/ARMv7 QEMU lab, recovered JMCS executed its actual `ScreenCopyMain` callback; the target CFLite adapter added a distinct candidate beside that returned primary, and the receiver CFLite serializer round-tripped a laboratory-created server-info wrapper. The experiment did not execute `AirPlayCopyServerInfo` or an authenticated `/info` session; candidate fields and iPhone acceptance remain hypotheses. Focused host CoreFoundation/API17 compile: **2 passed**; receiver QEMU lab: **pass**; broader native group: **6 passed, 1 unrelated SETUP dispatcher harness link failure** (`__aeabi_memclr4`). Independent final ownership review found no actionable issue. Published SHA: `1f2f35408718628e5fa100021b702a96bbb3e147`. **0.0.1 acceptance remains incomplete** pending the receiver-owned server-info/session boundary.
- **0.0.1.2–0.0.1.4 — offline stock-server startup experiments:** 0.0.1.2 tried the stock server constructor in the preserved ARMv7 guest and timed out. 0.0.1.3 observed failed IP connects and a Bionic mutex wait during that constructor. 0.0.1.4 checked the prerequisite used by the original caller and found that the receiver run loop returned null. Private probes and logs were retained. Published SHA: **none for these intermediate probes**.
- **0.0.1.5 — genuine no-session control:** bringing up guest loopback with no QEMU NIC allowed the stock run loop and server constructor to complete. Original `AirPlayCopyServerInfo` returned a receiver-built dictionary without `displays`. Target CFLite round-tripped it, and both disabled augmentation and the missing-displays rejection left the serialized output unchanged. The receiver-owned objects were released and the probe exited cleanly. Published SHA: **none for the private control**. Next: exercise the existing candidate in the receiver-built dictionary with the display input explicitly supplied by the lab.
- **0.0.1.6 — candidate in a receiver-built server-info dictionary:** a new test exposed that an empty factory array could yield a Type111-only list. The existing augmentation now rejects an empty factory array before allocating a candidate. The isolated API17 ARMv7 probe used original `AirPlayCopyServerInfo`, supplied a laboratory array containing the original seven-entry JMCS primary descriptor, and used the existing helper and target CFLite binary-plist serializer. Three iterations in one guest run preserved the primary and other server-info fields, checked independent candidate ownership, disabled behavior, failed replacement rollback, empty-array rejection, and cleanup. Host CoreFoundation ASan/UBSan and **11 focused native tests** passed, including ARMv7/API17 compilation. **0.0.1 remains incomplete.** The stock session-backed producer must supply `displays` without lab insertion, and the session-backed `/info` response and phone acceptance remain unverified. Published SHA: `892e505fab766cdf3b65e0c1495518f86a9803d3`. Hosted Offline CI and CodeQL passed. Next: obtain a normally initialized session in the preserved receiver runtime and observe the unmodified `displays` producer reaching the serializer before attempting any augmentation there.
- **0.0.1.7–0.0.1.9 — stock HTTP control experiments:** 0.0.1.7 timed out at the original server start command before opening a listener. 0.0.1.8 traced repeated `ENOENT` opening the guest's `/dev/urandom`. In 0.0.1.9, mounting the standard guest device filesystem enabled the original listener in the NIC-less VM. A single ordinary loopback `GET /info` returned HTTP 200 and a binary plist containing a stock dictionary with no `displays`. Stock stop and cleanup succeeded. These are private execution iterations with a public evidence record and no new product implementation. The additional result verifies the original HTTP serializer in its sessionless control path. The missing requirement for 0.0.1 is a normally initialized receiver-owned session and screen state that supplies `displays` through that path. Keep advertisement active; capability negotiation remains locked.
- **0.0.1.10 — archived full-startup environment correction:** the September vendor configuration and the advertisement guest's `j_config.xml` are byte-identical. The September userdata archive records that runtime path as a symlink to the vendor file. The preserved full JMCS startup guest already mounts the device filesystem and starts Binder, but leaves loopback down. Enabling only guest loopback lets its original startup progress past the earlier CF run-loop wait: main reaches signal wait, the dispatch worker enters select, and TCP listeners appear by the final snapshot. The unchanged baseline had ten threads and no IP listeners. No application delegate or session structure was supplied by the experiment.
- **0.0.1.11 — full-startup HTTP control:** the corrected full JMCS guest answered one ordinary loopback `GET /info` with HTTP 200 and a binary plist. The API17 client compiled with warnings treated as errors and exited 0. The existing bounded process timeout then stopped the guest receiver. This establishes normal application/server startup and HTTP delivery in the preserved guest, while session-backed displays remain unverified. The initial archive inventory is retained privately. The original comprehensive-runtime directory was recovered after the owner supplied its historical path. The November 7 Stage B manifest contains 82 artifacts across baseline, connected, and post-disconnect phases; its connected map has 57 unique file paths. The earlier lifecycle analysis records 162 command operations. Forty selected process/socket metadata files were copied into private USB storage with verified hashes. The Stage C analysis has now been recovered and hash-verified in private USB storage; it attributes socket deltas but establishes no callable session constructor or Type111 contract. Capability ordering review found Step 43P feature acceptance before `/info` in that comparative profile, so the existing gate is preserved. Next: inspect the now-working full receiver's session lifecycle and original display-property path using archived dependencies, within 0.0.1.x.
- **0.0.1.12 — recovered mapped-dependency experiment:** hypothesis: ordinary libraries present in the November connected process but absent from the guest might explain incomplete startup. All matching mapped files already in the guest are byte-identical to the archive. A private overlay adds the ten missing mapped libraries plus the separately observed `getprop` loader dependency. Actual original JMCS now maps the archived Bluetooth transport library, and the `getprop` link error is removed. One ordinary guest-loopback `/info` request again returns HTTP 200, a binary-plist header, 649 body bytes, and client exit 0. The bounded process timeout stopped JMCS with exit 137; the guest then reached its poweroff marker. These status/size checks do not establish identical plist contents, a session, or the display property. Missing library availability alone has not established the required session boundary. No session/authentication state was supplied and no external NIC was attached. Private overlay hashes and observations are retained. Next: identify the original session event and display-property selection in the corrected full receiver; no new vehicle diagnostic is justified by this experiment. **Milestone 0.0.1 remains INCOMPLETE.**
- **0.0.1.13 — parsed full-startup response comparison:** hypothesis: equal response lengths could hide a changed property graph. A warnings-as-errors API17/ARMv7 client retained the sessionless response body only in private USB guest logs. Host `plistlib` parsed both actual original-receiver responses. The control and library-overlay dictionaries each contain 19 fields, with equal field types and normalized values and no `displays` property. Thus ordinary library availability did not change this sessionless property graph. Both clients exited 0; both guests reached their poweroff markers after the bounded receiver timeout. This is actual original JMCS HTTP serialization with host-side parsing, not target-side augmentation or authenticated session acceptance. Selected November evidence, source manifest, verified lifecycle analysis and recovery index are hash-verified on the private USB drive. Static control-flow review identifies the session-creation call in the validated SETUP-method branch; `/info` bypasses it. The constructor creates its Screen object, invokes Honda’s session-created callback and delegate installation, then performs platform and optional session initialization. These session steps have not been exercised by the sessionless HTTP experiment. The iAP2/authentication association and preceding SETUP gates remain unresolved. Next: classify the exact non-secret parser prerequisites before selecting a lifecycle experiment; preserve all authentication gates. **0.0.1 remains INCOMPLETE.**
- **0.0.1.14 — debugger calibration and stock GET control:** the first tracer exceeded QEMU ARM hardware breakpoint resources and reported `ENOSPC`; the USB evidence volume had 135 GiB free. Reducing the concurrent slots to four allowed the original entry breakpoint and clone-thread setup to initialize. On this calibrated tracer, one ordinary stock loopback GET `/info` returned HTTP 200 and binary plist; no session-constructor, decrypt, or SETUP breakpoint fired. This verifies debugger setup and the sessionless control, not session event absence in unrelated untraced workers or authenticated session behavior. The `SETUP` request path is the only statically identified creator path; executing a deliberately incomplete SETUP could initialize and attach an unauthenticated session before rejecting security fields, and teardown is not automatic on the error response. Do not use that as an acceptance experiment. Next legitimate evidence source is separately authorized ordinary factory CarPlay plus narrow logs/config observations to correlate session-created and Screen properties; advertisement remains incomplete. **0.0.1.x remains INCOMPLETE.**
- **0.0.1.15 — reconcile normal Honda lifecycle evidence against internal advertisement requirement:** the November 2 verified inventory records 162 operations across baseline, ten factory lifecycle states, and restoration (19 ordinary ADB, 130 lifecycle, 13 restoration); the November 7 Stage B has 82 verified artifacts across disconnected/connected/post-disconnect phases. Stage B proves stable JMCS process identity, two persistent listeners, eight connected-only TCP/UDP rows released after disconnect, and mapped dependencies. A bounded token-count scan of all 324 November 2 raw artifacts (6,630,704 bytes) finds only one generic ScreenTransition and one AirPlayReceiverSessionScreen late-frame log occurrence; no ScreenCopyMain, CopyDisplaysInfo, AirPlayCopyServerInfo, /info, gMainScreen, screen_add_props, or displays property output. The previously proposed normal-session ADB/log observation duplicates already completed lifecycle coverage and would not resolve internal Screen association or serialized property contents. No new vehicle observation is proposed. Offline limitation: available ordinary captures and supported service/root metadata do not expose those in-process objects; a decisive future observation requires a separately authorized, supported diagnostic that exposes session-associated Screen properties and the receiver-produced /info object without modifying JMCS or disclosing security data. **0.0.1.x remains INCOMPLETE.**

- **0.0.2.0 — fail-closed capability consistency:** hypothesis: candidate arrays and server-info mutation must require accepted `altScreen`, matching the existing offline negotiation model. Both C advertisement helpers now reject unnegotiated or invalid capability state before allocation or mutation; the pure candidate-dictionary builder remains separate. Host CoreFoundation/API17 object compilation and existing negotiation regressions: **7 passed**; independent code review found no actionable issue. The ARM Unicorn harness built but crashed in Unicorn `mem_map` initialization before entering the ARM test function; no ARM execution is claimed. Target JMCS/CFLite was not rerun for this gate. The accepted state remains a caller-supplied test input, not Honda negotiation or authenticated session authority; **0.0.2 acceptance remains incomplete**. Published SHA: `451ad7a6e4d2829ae78495293c68a58614acb308`. Next: continue 0.0.3 SETUP responsibilities only through verified receiver interfaces; keep the accepted-feature producer dependency open and advance independent transport work if no SETUP hook is evidenced.

**Milestone integration status:** versions **0.0.1.x, 0.0.2.x, and 0.0.3.x remain incomplete**. Their helpers and transaction model are project-owned offline implementations; a receiver-owned `/info` session, Honda capability acceptance, and a version-matched Type111 SETUP call site have not been established.

**Future decoder/display verification requirements:** the current pipeline already uses API17 `DisplayManager`/`Presentation` in its synthetic lab host, `TextureView` over a decoder `Surface`, and the existing NVIDIA `MediaCodec` selection path. This does not establish Tegra simultaneous Type110/Type111 decoder capacity, exhaustion behavior, or production display compatibility. Version **0.0.8.x** must verify API17 display and Surface/TextureView behavior, concurrent Type110/Type111 decoder creation and ownership, hardware-decoder resource limits, Type110 continuity, and independent Type111 failure isolation. Version **0.0.9.x** must exercise repeated dual-stream start/stop, decoder exhaustion/failure, Surface loss/recreation, and sustained operation while recording frame delivery and Type110 continuity. A software H.264 fallback remains only a candidate to evaluate if a reproduced hardware limitation requires it; neither a one-context Tegra limit nor adequate software-decoding performance is established. Preserve the current decoder and rendering architecture until those tests identify a concrete requirement.

**SETUP dispatcher verification correction (not a product-version increment):** the ARM-only native test harness now supplies the missing `__aeabi_memclr4` helper. Host dispatcher and Honda bridge/API17 compile regressions: **4 passed**. The API17/ARMv7 production object and freestanding dispatcher test ELF compile and link; ELF32/ARM flags, Thumb entry, no named undefined symbols, and no relocations were confirmed. Unicorn then raised `SIGILL` inside `mem_map`/`init_cache_info`, before entering the test function, so ARM runtime execution is not established. The change is limited to the test harness; it does not connect the modeled dispatcher to JMCS or change production behavior.

- **0.0.4.0 — initial transport experiment, superseded:** hypothesis: an independently owned TCP listener can be prepared and withdrawn by parent/stream generation. The first harness had a bad invalid-address setup sequence and the API17 import assertion did not yet cover transport imports; review also identified blocking `accept()` after `poll()` and an unguarded first-peer slot. Focused verification failed before this version was publishable. Published SHA: **none**. Next: use nonblocking accept, deadline-aware retry, required peer authorization and the existing SETUP delivery lifecycle in 0.0.4.1.
- **0.0.4.1 — SETUP-bound transport ownership:** implementation adds a per-generation IPv4 listener, internal data-port candidate token, nonblocking bounded accept with a monotonic timeout, mandatory caller-supplied peer authorization, and cleanup through the existing `CLNativeSetupOps` and `HondaSetupBridge` lifecycle. The factory SETUP response remains pointer-identical in the combined harness. Host loopback plus SETUP/bridge/API17 ELF and Bionic-stub checks: **8 passed**; independent Codex Luna Medium review found no actionable findings. CMake/CTest was unavailable on this host, so the Python harness directly compiled and ran the same C sources. Hosted Offline CI reported one failure in the strict-C11 native transport compile test (2,888 passed, 40 skipped, 68 subtests passed); the captured compiler diagnostics were not included by that test helper, so the cause was not confirmed. CodeQL passed; the legacy API17 workflow failed at startup before job execution. The transport evidence uses modeled offline inputs: no Honda callback, authenticated peer, Type111 framing, accepted iPhone connection, or provider media handoff is established. **0.0.4 acceptance remains incomplete.** Published SHA: `55bb8d71b198f44a70c339b4eacbcecbf47a0467`.
- **0.0.4.2 — published transport portability checkpoint:** `c8602987aeaa3e982ff84f6fe19e88422f424306` declares the POSIX feature level for strict C11 and exposes native test diagnostics. The macOS task-guard fixture now checks the canonical path. Hosted Offline CI passed the previously failing Linux regression (**2,889 passed, 40 skipped, 68 subtests passed**), and CodeQL passed all five analyses. Legacy hosted API17 runtime verification still fails at startup. Transport remains partial at the JMCS binding, peer security, and framing boundaries.

The first independent ownership review found and the corrected implementation fixed an original-array lifetime defect on rollback. Its final review found no remaining actionable ownership issue in the disabled offline helper. The offline work used no vehicle or connected iPhone; `safeForHonda() == false`.
