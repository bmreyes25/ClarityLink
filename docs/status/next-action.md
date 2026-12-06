# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## Next engineering task

**Complete an offline, stock-preserving original JMCS secondary-display prototype.** Use the exact version-matched JMCS evidence already preserved in the repository and the existing Type110 response path. Establish the callback inputs, return contract, ownership, and rollback behavior before adding an independent display descriptor. Prove the Type110 response and listener remain byte-for-byte and behaviorally unchanged in the synthetic/offline regression.

Do not fabricate an initialized JMCS session or infer an ABI from another receiver. If the preserved offline runtime cannot create a genuine JMCS session, record that exact boundary and continue only with source-backed offline analysis. Do not install or exercise the prototype in a vehicle.

## Roadmap

1. Implement the missing original JMCS secondary-display functionality through an evidence-backed, version-matched boundary while preserving stock Type110.
2. Establish legitimate independent Type111 media delivery tied to the authenticated JMCS session, with receiver-owned format, stream identity, and teardown.
3. Connect genuine authorized video through the existing media provider, ReceiverGeneration, JNI, and MediaCodec path.
4. Establish standalone Android Presentation ownership on Mitsubishi Display 1, including normal factory-host release, warning precedence, withdrawal, process-death recovery, and restoration.
5. Complete physical integration only after technical review, qualified vehicle-safety review, exact owner authorization, and independently evidenced restoration prerequisites.
6. Refine display sizing and image quality after the integration contract is established.

## Existing work to reuse

- PR #204 contains the Campaign 47 synthetic provider-to-renderer pipeline and the Campaign 48 stream-withdrawal correction. It is open and unmerged.
- Campaign 47 is synthetic API 17 evidence. It does not establish genuine iPhone media, Honda Display 1 admission, or physical scanout.
- Campaign 48's native regression passed, but the intermittent trigger remains unknown and its Android failure-path assertion has not run.
- Genuine iPhone Type111 negotiation observed with a separate PlayPort receiver is prior-art evidence only.

Do not restart completed native, provider, ReceiverGeneration, JNI, MediaCodec, TextureView, or Presentation work. Do not expand generic simulators or start another synthetic benchmark.

See [current status](current.md), [active blockers](blockers.md), [integration readiness](integration-readiness.md), and [architecture](../architecture/overview.md).
