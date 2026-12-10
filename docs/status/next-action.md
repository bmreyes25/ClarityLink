# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Next engineering task

**Campaign 54 — complete transport portability verification, then connect the existing receiver components through established contracts.**

`QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION`

- **Question:** Does the transport compile in the hosted strict-C11 environment, and can the next adapter connect accepted transport to existing provider ingress without inventing security, framing, or receiver authority?
- **Method:** Version 0.0.4.1 added a project-owned listener/accepted-socket owner and adapter for `CLNativeSetupOps`. The adapter delegates factory SETUP and readiness to their existing owners, exposes only an internal port token to a candidate builder, and commits listener acceptance from the existing delivery callback. The host harness drives `HondaSetupBridge` with modeled receiver and peer-authority inputs. Version 0.0.4.2 adds an explicit POSIX feature level before transport system headers and makes failed native test compilation print captured diagnostics. The API17 build compiles the transport with the pinned NDK and checks imports against API17 Bionic stubs.
- **Observation:** Version 0.0.4.1 preserved the original factory callback and pointer-identical Type110 response; its listener remained prepared through serialization and became accept-ready only after modeled delivery confirmation. Missing or rejecting peer authorization failed closed; an authorized mock connected once; child and parent cleanup closed the owned descriptors. Local focused checks previously passed **8 tests**, but hosted Offline CI had one strict-C11 transport test failure (2,888 passed, 40 skipped, 68 subtests); that run did not expose compiler diagnostics. The focused 0.0.4.2 local checks passed, including ARMv7/API17 compilation and the macOS guard fixture correction. The hosted outcome is tracked on PR #213.
- **Conclusion:** The 0.0.4.2 feature-macro fix is a testable portability hypothesis, not a confirmed root cause until hosted verification passes. Transport ownership connects to project transaction and bridge lifecycles in offline tests, but no recovered JMCS call site or receiver-owned response dictionary is connected. The candidate token is not a CFLite object or verified wire field; peer authorization is mock-only, and no legitimate Type111 peer-security contract, framing, or provider handoff is established. Versions **0.0.1.x, 0.0.2.x, and 0.0.3.x remain partially complete** at their actual receiver integration boundaries. Type110 behavior and `safeForHonda() == false` remain preserved.
- **Next action:** Check hosted Offline CI for the 0.0.4.2 checkpoint and use the emitted compiler diagnostics if the transport test still fails. After that, inspect the existing `AuthorizedMediaProvider` ingress alongside the preserved transport/security evidence and connect only a receiver-owned, authorized, framed media boundary. Revisit JMCS `/info`, capability, and SETUP integration when a concrete executable receiver boundary is available; do not feed raw socket bytes to the provider.

The responsibility status is:

| Responsibility | ClarityLink coverage | Remaining gap |
|---|---|---|
| Secondary advertisement | Iteration 0.0.1.1 builds a separate candidate beside the real JMCS primary object and serializes it with target CFLite in a lab wrapper. | `AirPlayCopyServerInfo` with legitimate session context and genuine iPhone acceptance remain unverified; 0.0.1 is incomplete. |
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
