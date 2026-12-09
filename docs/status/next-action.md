# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Next engineering task

**CL-T111-JMCS-INTEGRATION-54 — connect the original JMCS callback boundary and independent secondary stream.** The offline experiment established that one stock proxy callback table dispatches distinct reference values, while the actual internal JMCS constructor cannot initialize without receiver-owned iAP2 context and stock Start/Stop use shared worker/sink state. Continue at the existing authorized SETUP contract: identify a version-matched JMCS callback that can supply accepted parent/connection/generation, receiver-owned configuration, media bytes, and teardown to the independently owned Type111 path. Do not route a second stream through stock Start/Stop or bind sentinel/test refs. Only connect a stream to the existing provider, ReceiverGeneration, JNI, MediaCodec, TextureView, and Clusters-inspired host after those identities and ownership contracts are available.

The hash-matched receiver evidence locates the complete-write result in `SocketWriteData`: status 0 means all response iovecs were consumed by the local socket, status 11 means partial progress or EAGAIN and retry, and other terminal errors may follow a written prefix. The bridge now normalizes those statuses without activating on retry. A supported observer from the original JMCS state machine to this helper remains unestablished, so this adapter is not a production integration point and Type111 remains disabled there.

The provider now pins the first codec configuration accepted for each bound stream tuple and sends it to that exact `ReceiverGeneration` decoder before the first access unit. A Type111 mismatch retires only that stream; a replacement generation creates a fresh decoder configuration. JNI currently supplies fixture-extracted configuration and remains test-only. The original callback registration is a single global table and its wrappers dispatch distinct references, but the stock JMCS media start/stop functions operate shared worker/sink state. The actual constructor experiment returned `-6735` before creating a stream in a sessionless offline guest; the exact failure precondition was not isolated. No genuine Type111 session or original JMCS-to-provider media connection is established. The next step is to find a version-matched, authorized receiver event boundary that can bind genuine stream identity/configuration/media to the existing provider; if no such boundary is supported, keep production ingress disabled and advance independent implementation at the authenticated SETUP contract. See [the callback boundary trace](../../research/carplay/screenstream-callback-boundary.md).

Do not fabricate an initialized JMCS session or infer an ABI from another receiver. If the preserved offline runtime cannot create a genuine JMCS session, record that exact boundary and continue only with source-backed offline analysis. Do not install or exercise the prototype in a vehicle.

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
