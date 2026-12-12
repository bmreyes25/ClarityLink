# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Active dependency — authorized receiver development interface

Campaigns 65–66 retain the single Campaign 64 state owner and add a concrete
four-field lab descriptor producer, secondary copy and withdrawal path to the
existing API17 ARMv7 native companion build. The lab path is a project test
format, not Honda production schema. The remaining production dependency is a
version-matched authorized receiver interface supplying the initialized
session's primary descriptor and generation, same-session accepted capability,
authoritative descriptor schema/constructor and validator, synchronous
contribution point before response serialization, and withdrawal tied to that
same session. The owner context preserves existing
`CLInfoSessionView`/`CLDisplayProfile` layouts. Until such a contract exists,
production descriptor construction stays disabled and no Honda compatibility
claim is made.

The full local suite passes **2,930 tests, 29 skipped, 68 subtests**, with
strict API17 ARM/Unicorn execution. On published commit `9a2d240`, hosted
[Offline CI 48947907297](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907297),
[CodeQL 48947907235](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907235),
and [API17 runtime recovery 48947907226](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907226)
all passed. The API17 run's bounded evidence receipt is available
[here](https://github.com/bmreyes25/ClarityLink/actions/runs/48947907226/artifacts/16605359007).
The runtime test is CL-R12 laboratory evidence only; it says nothing about an
initialized Honda receiver or vehicle display output. Two previously failing
Offline CI steps were corrected: the ARM source list now links the receiver
state source, and the freestanding test harness supplies NDK 27's generated
`__aeabi_memclr8` helper using the established SETUP-test pattern.

A separate protected-baseline public-safety workflow continues to report
`startup_failure` with zero jobs (latest run
[47905945906](https://github.com/bmreyes25/ClarityLink/actions/runs/47905945906)).
Its checkout action is allowed by current policy, and repository-controlled
causes have not been identified. Repository owner follow-up: inspect organization
and repository Actions policy plus startup logs for this run. Do not rely on
those failed checks as a safety approval.

Campaign 67 executed the existing project-owned producer fixture through the
built ARMv7 companion DSO on the API17 ARM emulator. It passed initialization,
lab descriptor construction, advertisement, original-primary preservation,
capability-withdrawal rejection, stale-generation rejection, replacement, and
cleanup. The first SIGILL exposed an unnecessary NEON build setting; VFPv3-D16
now matches the tested emulator's CPU and the ELF attributes. See the [runtime
report](../../step-reports/CL-T111-NATIVE-PRODUCER-RUNTIME-67.md) and [Campaign
66 comparison](../../step-reports/CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md).
Campaign 68 rechecked the existing code and inputs against the Audi/Škoda
extension architecture. The existing state and advertisement path already
cover the project-owned responsibilities for primary preservation, secondary
identity/role, separate geometry, accepted-capability and generation gates,
validation, withdrawal, and cleanup. No further lab implementation is
justified from the available inputs. The exact remaining dependency is an
authorized, version-matched interface for firmware 1.F1A2.45 that supplies the
initialized JMCS session/generation and primary objects, accepted Type111
capability, production descriptor constructor/schema/validator and negotiated
geometry, a pre-serialization contribution point, and same-session withdrawal
and termination callbacks. The bounded [Campaign 54 review](../../step-reports/cl-54-receiver-compatibility-authority.md)
found no such public contract; the Audi/Škoda hooks and QNX ABI are not Honda
authority. A separately initialized companion is not initialized-JMCS
integration. See [Campaign 68](../../step-reports/CL-T111-RECEIVER-EXTENSION-68.md).

No additional ordinary Honda read-only diagnostic artifact would materially
change this decision: the missing datum is an authorized development API/source
contract, not another observation of the shipped binary or display topology.
Do not repeat the producer runtime, broad artifact inventory, or sessionless
`/info` experiment. If the version-matched contract becomes available, test a
minimal adapter through the existing owner with primary-preserving and
capability-withdrawal negative controls, then compile API17 ARMv7. The latest
accepted checkpoint remains **0.0.1.16**. Do not mark v0.0.1.x complete until
an authorized initialized receiver emits its secondary advertisement with
original Type110 preserved.

# Campaign 65 — receiver-side advertisement engineering

**Current result:** Step 1 input specification is published at **0.0.1.16**.
The prior current-status record already uses 0.0.1.15 for an earlier evidence
iteration; preserve that history. Continue the sequence as follows:

| Step | Checkpoint | Current state | Acceptance gate |
|---|---:|---|---|
| 1. Authoritative receiver input specification | 0.0.1.16 | Complete as a bounded input inventory; production semantics remain unavailable | Identify every required input and provenance; separate known values from unknown production rules |
| 2. Secondary descriptor factory | **Open; 0.0.1.17 not assigned** | Concrete lab-only descriptor builder/validator now reuses owner state and advertisement copy; production construction remains disabled | Authorized Honda descriptor schema/role, construction authority, negotiated geometry and validation rules |
| 3. Initialized receiver integration | 0.0.1.18 | Not established | Supported source/SDK call site with live session identity, accepted capabilities, and lifecycle notifications |
| 4. Receiver-generated secondary advertisement | 0.0.1.19 | Not established | Actual authorized receiver output, unchanged primary, supported withdrawal, restored primary-only output, and negative control |

The single authoritative input specification is the
[receiver advertisement input specification](../architecture/receiver-advertisement-inputs.md).
Campaign 66 added project-owned construction for an explicitly lab-only
four-field descriptor and included the existing state/advertisement code in the
API17 ARMv7 shared-object build. The latest accepted numerical checkpoint
remains **0.0.1.16**; lab construction does not satisfy production Step 2.
Production Steps 2–4 require a legitimate version-matched receiver interface
with initialized primary/session inputs, same-session accepted capability,
descriptor construction/schema/validation, and publication/withdrawal call
points. Keep the lab policy separate and do not fabricate Honda values.

## Historical next action — Campaign 58 (superseded)

**Campaign 58 keeps 0.0.1.x open.** Obtain a version-matched supplier contract or authorized source build for the initialized display producer. The [recovered init declaration](../../step-reports/41c-jmcs-init-service.md) and Android 4.2 loader support show that an authorized service build can load a separate library through LD_PRELOAD. This establishes a platform loading seam, not the receiver callback or session-data access. After startup, reviewed Binder interfaces expose application and display controls, while the receiver session, main screen registration, and server-info construction remain internal to JMCS. The checked SETUP path handles Type110 and skips Type111, which establishes behavior in that binary path without establishing intent or a universal product limitation. Static analysis places setup and serialization in the original process but does not prove secondary behavior. The [startup review](../../research/runtime/r6c-carplay-startup-chain.md) places session handling in the native receiver. The [display review](../../research/carplay/honda-altscreen-gap-analysis.md) traces one main screen statically. These observations do not establish an external registration point or deliberate suppression. The missing sessionless property is specific to that state.

Use one initialized, authorized bench session to compare a stock response, a contribution from that same owner and withdrawal. Verify the receiver supplies the primary, preserves its fields, adds exactly one independent descriptor when enabled and restores stock on rejection or withdrawal. Record the receiver's serialized result with same-session provenance. Keep later peer acceptance, media and physical presentation separate. Do not repeat sessionless requests or normal lifecycle logging.

**Campaign 59 result:** Reused the API17 ARM test harness with generation and array ownership cases. NDK compilation and Unicorn execution passed. Host ASan/UBSan transport and dual-output media tests passed. The existing API17 ARM and x86 AVDs could not boot under the installed Apple Silicon Emulator 37.2.12. PR and manual GitHub workflow runs produced zero jobs. The hosting failure is suspected infrastructure. A local Android runtime lifecycle result remains unavailable.

The decisive supplier interface must provide the initialized session's primary descriptor, accepted-feature state, a supported synchronous contribution point before response serialization, and withdrawal tied to that same session generation. No additional factory files or another sessionless request resolve this dependency.

### Historical Campaign 54 experiment

`QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION`

- **Question:** Can the existing candidate be installed and serialized in the stock server-info object while preserving the original primary?
- **Method:** In the preserved API17 ARMv7 guest, start only the original receiver run loop and server constructor, with guest loopback and no external NIC. Call the original builder with no session, then separately test replacing the displays array in its output after supplying the actual original primary descriptor as laboratory input.
- **Observation:** The genuine no-session builder omits `displays`. When the probe supplies the primary array, target CFLite round-trips both descriptors and preserves the primary. Disabled behavior, replacement rollback, empty-array rejection, and cleanup passed. The probe exited cleanly. The follow-up guest used the standard device filesystem to satisfy stock server startup. One ordinary loopback `GET /info` received HTTP 200 and a stock binary plist without `displays`. Stock stop and cleanup succeeded. The 0.0.1.6 advertisement and 0.0.4.2 transport checkpoints passed hosted Offline CI and CodeQL.
- **Conclusion:** The outer object now comes from original JMCS. The display array in the augmentation case is supplied by the laboratory. The original HTTP response is verified in a sessionless control. Session-backed `displays` construction and delivery through authenticated `/info` remain open.
- **Historical follow-up:** Campaign 54 continued from the corrected full JMCS startup guest. Its archived vendor configuration is already present, and enabling guest loopback resolves the earlier CF initialization stall. The original application now starts its listener and answers a sessionless HTTP `/info` request. The November raw artifact root and Stage C analysis are recovered and preserved privately with hashes. Comparing its 57 mapped paths found ten absent libraries; the 0.0.1.12 overlay removes an ordinary loader error and enables stock Bluetooth transport loading, but the subsequent 0.0.1.13 parsed comparison now verifies equal 19-field dictionaries, including field types and normalized values, with no `displays` property. Actual original HTTP serialization is distinguished from host-side plist parsing. Static review places session creation in the validated SETUP-method path, which `/info` bypasses. A four-slot hardware-breakpoint tracer now calibrates on the ordinary GET control; its initial ENOSPC was debug-register exhaustion, with 135 GiB storage free. The control reaches HTTP 200/binary plist and records no session-constructor entry hit in the traced process; it does not establish session state or global absence. Static evidence says an incomplete SETUP can attach a session before missing security data is rejected, so that is not an acceptable acceptance experiment. The recovered 162-operation November 2 lifecycle capture and 82-artifact November 7 Stage B already include normal session startup, operation, disconnection, cleanup, ordinary ADB, filtered logs and root metadata. Targeted token-count review finds no ScreenCopyMain/CopyDisplaysInfo/server-info/displays property values in those raw logs; repeating ADB logging cannot reveal the internal receiver-owned objects. Do not request another normal lifecycle session. The precise unresolved dependency is an independently authorized supported diagnostic path exposing the session-associated Screen properties and the receiver-produced /info dictionary/serialization without receiver modification or security-data access. Until such a path is established, keep 0.0.1.x incomplete; preserve the accepted-feature gate and all later milestones. Keep the native accepted-feature gate while Honda ordering remains unverified. A comparative Step 43P trace records feature acceptance before `/info`.


The responsibility status is:

| Responsibility | ClarityLink coverage | Remaining gap |
|---|---|---|
| Secondary advertisement | Iteration 0.0.1.6 verifies augmentation and target CFLite serialization in the real stock server-info dictionary using a lab-supplied array containing the stock primary. | `AirPlayCopyServerInfo` with legitimate session context and genuine iPhone acceptance remain unverified; 0.0.1 is incomplete. |
| Secondary capability | Iteration 0.0.2.0 requires accepted `altScreen` before array or server-info mutation; the existing Python model still owns proposal filtering. | The accepted state has no version-matched Honda producer/session binding; receiver acceptance and phone behavior remain unverified. |
| Accepted stream identity | Existing `CLNativeSetupOps`/`HondaSetupBridge` and provider validate synthetic parent/stream generations and connection identity; the dispatcher harness now builds for API17/ARMv7. | The modeled callbacks are not wired into original JMCS. No version-matched Type111 hook or legitimate Type111 identity is established. |
| Independent transport ownership | Version 0.0.4.1 adds a generation-keyed listener/accepted-socket owner and connects it to `CLNativeSetupOps`/`HondaSetupBridge` delivery and withdrawal callbacks in an offline harness. | No actual JMCS call site, Honda response-field contract, authorized peer-security inputs, or transport-to-provider media handoff is established. |
| Receiver-owned configuration | Provider configuration is pinned to the matching stream generation and delivered to its decoder before access units. | JNI supplies fixture configuration; no original JMCS configuration event reaches it. |
| Authorized media delivery | Response delivery gating and synthetic provider ingress are implemented. | No genuine same-session authority or JMCS-to-provider media edge exists. |
| Child and parent teardown | SETUP bridge models rollback, delivery, child withdrawal, and parent end. Provider parent withdrawal now checks generation and preserves Type110. | No supported hook/event connects original JMCS teardown to the project-owned child. |

The version-matched Type110 `streamConnectionID` KDF and per-screen AES-CTR state must not be treated as a Type111 security contract. The HTTP control-session finalizer is a real parent teardown path, but attaching a project child there is not established. See the bounded [screen-stream trace](../../research/carplay/screenstream-callback-boundary.md), [accepted descriptor trace](../../research/carplay/accepted-fd-dataflow.md), [Type110 crypto trace](../../research/carplay/honda-screen-crypto.md), and [HTTP/session cleanup trace](../../research/carplay/honda-http-failure-session-cleanup.md).

Do not fabricate an initialized JMCS session or infer an ABI from another receiver. Do not install or exercise the prototype in a vehicle.

### Primary Honda display reference

Use [`alexpotv/Clusters`](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) as the primary comparative Honda external-display reference for this campaign. Pin the reviewed source to commit `2b9844e4c174df281de99e8e084ae7ee52ad1f61`; the relevant entrypoints are [`ClusterDisplayService.java`](https://github.com/alexpotv/Clusters/blob/2b9844e4c174df281de99e8e084ae7ee52ad1f61/app/src/main/java/com/example/clusterapp/ClusterDisplayService.java) and [`INSTALL.md`](https://github.com/alexpotv/Clusters/blob/2b9844e4c174df281de99e8e084ae7ee52ad1f61/INSTALL.md). The project describes a 2016–2021 10th-generation Civic Android 4.2.2 head unit and shows an external-display service, display-context/window handling, and Mitsubishi service bindings. The owner reports that alexpotv explicitly permitted adaptation of relevant display-host code with attribution. Adapt only the relevant display/window-host behavior; do not reuse undocumented Binder transaction values, telemetry access, or installation procedures. This permission and reference are not proof of 2018 Clarity compatibility, a supported JMCS callback, factory-display restoration, warning preservation, or safe vehicle behavior.

The project owner reports that alexpotv said root was needed for CAN telemetry, not cluster rendering, and that the instrument cluster independently renders factory warnings over the head unit's video feed. Treat both statements as developer-reported evidence, not independently verified behavior or a Clarity compatibility result. Campaign 54 should inspect rendering and window ownership separately from telemetry; it must not infer root-free Clarity admission, warning preservation, or the same display handoff on the Clarity.

### Installation and independent restoration feasibility

The pinned Clusters implementation selects the last enumerated display, creates a display context, adds a `TYPE_SYSTEM_OVERLAY` window, and calls `removeView` from service `onDestroy`; its install guide says API 17 installs declared overlay permission automatically and describes USB device-mode setup. These are Civic-specific implementation and owner-reported recovery steps, not Clarity authorization or proof that force-stop, process death, and ordinary service shutdown restore Display 1 identically. ClarityLink's host already binds a specific `Display` object, checks `SYSTEM_ALERT_WINDOW`, keeps `safeForHonda()` false, and synchronously requests `removeViewImmediate` on close. A minimal app still needs a lifecycle owner and the manifest permission for any later approved runtime evaluation. Independent restoration under normal stop, force-stop, and process death remains unverified; no vehicle installation procedure is authorized here.

## Roadmap

1. Implement the missing original JMCS secondary-display functionality through an evidence-backed, version-matched boundary while preserving stock Type110.
2. Establish legitimate independent Type111 media delivery tied to the authenticated JMCS session, with receiver-owned format, stream identity, and teardown.
3. Connect genuine authorized video through the existing media provider, ReceiverGeneration, JNI, and MediaCodec path.
4. Establish Clusters-inspired independent Android window ownership on Mitsubishi Display 1, including normal factory-host release, warning precedence, withdrawal, process-death recovery, and restoration.
5. Complete physical integration only after technical review, qualified vehicle-safety review, exact owner authorization, and independently evidenced restoration prerequisites.
6. Refine display sizing and image quality after the integration contract is established.

### Later decoder and display gates

- **0.0.8.x offline verification:** verify API17 `DisplayManager`/`Presentation` behavior, existing `TextureView` and decoder `Surface` lifecycle, and simultaneous Type110/Type111 NVIDIA hardware decoder ownership on the preserved Tegra-compatible path. Exercise resource exhaustion and Type111 failure while measuring Type110 continuity. These tests must establish whether the device supports the required concurrent contexts; do not assume a one-context limit.
- **0.0.9.x stabilization:** repeat dual-stream start/stop and long-duration runs; inject decoder creation/decode failure and Surface loss/recreation; verify independent Type111 teardown and Type110 continuity. Evaluate an API17-compatible software H.264 decoder only if a reproduced hardware limitation warrants it, and measure whether it meets playback requirements before designing a fallback. No software fallback or competing renderer is currently justified.

## Existing work to reuse

- Campaign 52 consolidates the current-main base with the full compatible PR #197–204 implementation stack, including Campaign 47's synthetic provider-to-renderer pipeline and Campaign 48's stream-withdrawal correction. The main-target integration branch and its PR state are recorded in the [Campaign 52 closeout](../../step-reports/CL-REPO-MAIN-INTEGRATION-52.md).
- Campaign 47 is synthetic API 17 evidence. It does not establish genuine iPhone media, Honda Display 1 admission, or physical scanout.
- Campaign 48's native regression passed, but the intermittent trigger remains unknown and its Android failure-path assertion has not run.
- Genuine iPhone Type111 negotiation observed with a separate PlayPort receiver is prior-art evidence only.

Do not restart completed native, provider, ReceiverGeneration, JNI, MediaCodec, TextureView, or Presentation work. Do not expand generic simulators or start another synthetic benchmark.

See [current status](current.md), [active blockers](blockers.md), [integration readiness](integration-readiness.md), and [architecture](../architecture/overview.md).
