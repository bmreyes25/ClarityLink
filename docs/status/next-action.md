# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Next engineering task

**CL-T111-DIRECT-INTEGRATION-53 — complete an offline, stock-preserving original JMCS secondary-display prototype.** Use the exact version-matched JMCS evidence already preserved in the repository and the existing Type110 response path. Establish the callback inputs, return contract, ownership, and rollback behavior before adding an independent display descriptor. Prove the Type110 response and listener remain byte-for-byte and behaviorally unchanged in the synthetic/offline regression.

Do not fabricate an initialized JMCS session or infer an ABI from another receiver. If the preserved offline runtime cannot create a genuine JMCS session, record that exact boundary and continue only with source-backed offline analysis. Do not install or exercise the prototype in a vehicle.

### Primary Honda display reference

Use [`alexpotv/Clusters`](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) as the primary comparative Honda external-display reference for this campaign. Pin the reviewed source to commit `2b9844e4c174df281de99e8e084ae7ee52ad1f61`; the relevant entrypoints are [`ClusterDisplayService.java`](https://github.com/alexpotv/Clusters/blob/2b9844e4c174df281de99e8e084ae7ee52ad1f61/app/src/main/java/com/example/clusterapp/ClusterDisplayService.java) and [`INSTALL.md`](https://github.com/alexpotv/Clusters/blob/2b9844e4c174df281de99e8e084ae7ee52ad1f61/INSTALL.md). The project describes a 2016–2021 10th-generation Civic Android 4.2.2 head unit and shows an external-display service, display-context/window handling, and Mitsubishi service bindings. It is a comparative implementation, not proof of 2018 Clarity compatibility, a supported JMCS callback, factory-display restoration, or safe vehicle behavior. Extract lifecycle and ownership questions from it; do not copy its code or installation procedure, reuse its undocumented Binder transaction values, or perform vehicle operations.

The project owner reports that the Civic developer said root was needed for vehicle telemetry, not cluster rendering, and that factory rendering remains underneath the application's independent window. Treat this as developer-reported Civic behavior, not independently verified Clusters evidence and not a Clarity compatibility result. Campaign 53 should inspect the source's rendering and window-ownership path separately from its telemetry access; it must not infer that Clarity rendering needs root or that the same display handoff exists on the Clarity.

## Roadmap

1. Implement the missing original JMCS secondary-display functionality through an evidence-backed, version-matched boundary while preserving stock Type110.
2. Establish legitimate independent Type111 media delivery tied to the authenticated JMCS session, with receiver-owned format, stream identity, and teardown.
3. Connect genuine authorized video through the existing media provider, ReceiverGeneration, JNI, and MediaCodec path.
4. Establish standalone Android Presentation ownership on Mitsubishi Display 1, including normal factory-host release, warning precedence, withdrawal, process-death recovery, and restoration.
5. Complete physical integration only after technical review, qualified vehicle-safety review, exact owner authorization, and independently evidenced restoration prerequisites.
6. Refine display sizing and image quality after the integration contract is established.

## Existing work to reuse

- Campaign 52 consolidates the current-main base with the full compatible PR #197–204 implementation stack, including Campaign 47's synthetic provider-to-renderer pipeline and Campaign 48's stream-withdrawal correction. The main-target integration branch and its PR state are recorded in the [Campaign 52 closeout](../../step-reports/CL-REPO-MAIN-INTEGRATION-52.md).
- Campaign 47 is synthetic API 17 evidence. It does not establish genuine iPhone media, Honda Display 1 admission, or physical scanout.
- Campaign 48's native regression passed, but the intermittent trigger remains unknown and its Android failure-path assertion has not run.
- Genuine iPhone Type111 negotiation observed with a separate PlayPort receiver is prior-art evidence only.

Do not restart completed native, provider, ReceiverGeneration, JNI, MediaCodec, TextureView, or Presentation work. Do not expand generic simulators or start another synthetic benchmark.

See [current status](current.md), [active blockers](blockers.md), [integration readiness](integration-readiness.md), and [architecture](../architecture/overview.md).
