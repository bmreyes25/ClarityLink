# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Next engineering task

**Campaign 54 — continue the receiver extension through evidence-supported boundaries.**

`QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION`

- **Question:** Can the secondary candidate be serialized beside the unchanged primary using the version-matched JMCS object model?
- **Method:** Iteration 0.0.1.1 reused Campaign 43's actual JMCS display callback in the preserved API17/ARMv7 guest, the Honda CFLite adapter, and the existing candidate builder; exercised ownership, replacement/rollback, and receiver-side property-list serialization. Iteration 0.0.2.0 aligned the C advertisement gate with the existing accepted-feature model. A verification-only correction added the missing ARM test-harness `__aeabi_memclr4` helper and reran the SETUP dispatcher regression.
- **Observation:** The actual callback returned the seven-entry primary descriptor. The candidate was separate, the original descriptor remained unchanged, and the target CFLite serializer round-tripped a laboratory server-info wrapper. The top-level wrapper was not returned by `AirPlayCopyServerInfo`; no authenticated JMCS session context was available, and the phone-facing `/info` request was not executed. The capability host/API17 checks passed. The SETUP host and bridge checks passed **4 tests**; the ARMv7 test ELF now compiles and links with its required symbols. Unicorn raised `SIGILL` in `mem_map` before the ARM entry point, so no ARM runtime result is claimed.
- **Conclusion:** The disabled candidate builder, target CFLite object/serialization behavior, and synthetic fail-closed accepted-feature gate are executable. The C gate takes only a caller-supplied state; no version-matched Honda capability negotiation or session binding is established. The SETUP dispatcher remains a project-owned offline boundary; it is not invoked by recovered JMCS. Production advertisement and iPhone acceptance remain unverified. Type110 remains unchanged; 0.0.1, 0.0.2, and 0.0.3 acceptance gates stay open.
- **Next action:** Start 0.0.3 only at a receiver interface whose calling convention, ownership, and session context are evidenced. Do not bind the synthetic bridge ABI to an unverified address or treat test callbacks as authorization. If the reviewed JMCS SETUP path exposes no Type111 hook, preserve that dependency and advance independent 0.0.4 transport ownership work using established networking interfaces. Revisit `/info` only with legitimate receiver-owned server-info/session context; do not fabricate it or repeat the sessionless constructor experiment.

The responsibility status is:

| Responsibility | ClarityLink coverage | Remaining gap |
|---|---|---|
| Secondary advertisement | Iteration 0.0.1.1 builds a separate candidate beside the real JMCS primary object and serializes it with target CFLite in a lab wrapper. | `AirPlayCopyServerInfo` with legitimate session context and genuine iPhone acceptance remain unverified; 0.0.1 is incomplete. |
| Secondary capability | Iteration 0.0.2.0 requires accepted `altScreen` before array or server-info mutation; the existing Python model still owns proposal filtering. | The accepted state has no version-matched Honda producer/session binding; receiver acceptance and phone behavior remain unverified. |
| Accepted stream identity | Existing `CLNativeSetupOps`/`HondaSetupBridge` and provider validate synthetic parent/stream generations and connection identity; the dispatcher harness now builds for API17/ARMv7. | The modeled callbacks are not wired into original JMCS. No version-matched Type111 hook or legitimate Type111 identity is established. |
| Independent transport ownership | `ReceiverGeneration` creates separate per-stream resources; the provider owns bounded per-stream media state. | The current transport is test-only. No Type111 listener/accepted socket and security inputs are established. |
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

## Existing work to reuse

- Campaign 52 consolidates the current-main base with the full compatible PR #197–204 implementation stack, including Campaign 47's synthetic provider-to-renderer pipeline and Campaign 48's stream-withdrawal correction. The main-target integration branch and its PR state are recorded in the [Campaign 52 closeout](../../step-reports/CL-REPO-MAIN-INTEGRATION-52.md).
- Campaign 47 is synthetic API 17 evidence. It does not establish genuine iPhone media, Honda Display 1 admission, or physical scanout.
- Campaign 48's native regression passed, but the intermittent trigger remains unknown and its Android failure-path assertion has not run.
- Genuine iPhone Type111 negotiation observed with a separate PlayPort receiver is prior-art evidence only.

Do not restart completed native, provider, ReceiverGeneration, JNI, MediaCodec, TextureView, or Presentation work. Do not expand generic simulators or start another synthetic benchmark.

See [current status](current.md), [active blockers](blockers.md), [integration readiness](integration-readiness.md), and [architecture](../architecture/overview.md).
