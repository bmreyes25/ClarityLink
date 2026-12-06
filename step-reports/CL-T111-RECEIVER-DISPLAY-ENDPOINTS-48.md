# CL-T111 Receiver and Display Endpoints 48

## Result

Campaign 48 advances the teardown boundary by removing a Java fallback that
could close the whole receiver when Type111-only cleanup failed. A focused
native regression now covers a stale Type111 withdrawal against a newer live
binding while Type110 continues. No genuine Honda Type111 source or standalone
Honda Display 1 admission contract was established. `safeForHonda()` remains
`false`.

## QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION

**Question →** Which receiver and display interfaces are still missing, and
does Campaign 47's stream-withdrawal failure have an evidenced root cause?

**Method →** Started from PR #203 commit `31d601456b15d1ebda305e2b8fd12dfe7a032a58`.
Reviewed its provider/JNI/TextureView code and report, existing pinned source
comparisons for LIVI, xcertplay, DiPlay, ChairPlay, PlayPort, carlink_linux and
Audi/VW MHI2 integrations, and the preserved Mitsubishi APK/ODEX/framework,
Binder, window, and display findings. The Campaign 47 runtime receipt is not in
this checkout's ignored `build/r7c2/runtime/pipeline-47/` directory; only the
public report's failure summary is present. No vehicle, phone, Honda service,
or private evidence was accessed.

**Observation →** The provider serializes bind/enqueue/drain/close under its
mutex. `close_stream` drops that stream's queued access units, synchronously
retires its `ReceiverGeneration` stream (including decoder-owned sink cleanup),
then clears the provider binding. The Java TextureView callback releases the
borrowed Surface wrapper only after it returns. The old failure branch instead
called `nativeDisconnect`, which closes the persistent provider and both
receiver streams. The exact runtime state that led to the failed count is not
recoverable from the checked-in evidence.

**Conclusion →** The proven defect was unsafe failure handling, not a proven
provider race root cause. Campaign 48 now preserves the receiver and native
Surface handle when Type111 close is unconfirmed, allowing final receiver
teardown to own cleanup and avoiding an automatic Type110 outage. This is
fail-closed for the test case: it reports the failed close and does not claim
withdrawal success. A later receipt with detailed ordering is needed to
identify the intermittent trigger.

**Next action →** Run the focused API-17 integrated case with retained event
ordering and native resource counts at callback entry, provider-close return,
receiver stream retirement, Surface-handle release, and post-withdrawal. Run it
only to diagnose the unresolved transition; do not repeat the soak. Keep a
failed close as a failure and verify Type110 remains admitted and decodable.

## Receiver source assessment

The checked-in pinned source review records the relevant implementation facts
and their portability limits in
[`cl-jmcs-secondary-display-44.md`](../research/native/cl-jmcs-secondary-display-44.md)
and [`type111-implementation-comparison.md`](../docs/research/references/type111-implementation-comparison.md).
The cross-project implementations have these concrete responsibilities:

| Source family | Observed implementation responsibility | What it cannot supply to Honda JMCS |
|---|---|---|
| LIVI | Distinct Type110/111 display descriptors and identities; session-owned stream listeners; Type111 SETUP dispatch; separate close paths. | Honda's authenticated session authority, negotiated values, or a compatible JMCS callback ABI. |
| xcertplay / DiPlay / PlayPort; ChairPlay inherits this standalone receiver family | Optional cluster descriptor and separate stream listener/connection; independent stream lifecycle. DiPlay adds identity-scoped UI/keyframe behavior. | An additive receiver component inside JMCS. These are standalone receivers with their own session and accessory authority. |
| carlink_linux | Separates display/`altScreen` capability agreement from Type111 VideoConfig/VideoFrame handling and display sink ownership. | A Honda Type111 receiver session or a proven API17/JMCS plugin contract. |
| Audi/VW MHI2 AltScreen integrations | Platform-specific hook/receiver connection to a separately managed cluster renderer and display plane. | Honda receiver hooks, display-plane identifiers, credentials, or warning arbitration. |

These sources support a concrete integration dependency list, not a new
capability model. A legitimate JMCS extension needs: (1) an authorized second
display descriptor and independent identity; (2) capability agreement in the
existing authenticated session; (3) a second SETUP/stream identifier tied to
that session; (4) receiver-owned negotiated codec configuration, dimensions,
timestamps and buffer lifetime; (5) authorized H.264 access-unit delivery to
the existing provider/receiver bridge; and (6) independent EOS, withdrawal,
failure and teardown that leaves factory Type110 owned by JMCS.

The extant native bridge can accept such media only after a production
authority and callback contract exists. The current working integration is
explicitly synthetic-only. The modern receiver projects do not document a
permitted way to join JMCS's already-authenticated session or delegate its
stream keys. No receiver-side Type111 protocol code is justified until that
contract is supplied. Do not reuse a third-party accessory identity, bypass
session protection, or synthesize Honda authority.

### Exact source dependency

Request a version-matched, Honda/Mitsubishi-authorized JMCS extension interface
or receiver-maintainer contract covering the six responsibilities above,
including the permission/signing boundary and a documented teardown callback.
It must state whether the callback is within the existing authenticated
session and how it delivers negotiated H.264 configuration/access units without
duplicating or replacing factory Type110. A permitted modern receiver
component would need to document that same in-session delegation. Without
that artifact, genuine iPhone Type111 delivery through ClarityLink remains
unavailable; more synthetic media work cannot resolve it.

## Standalone Honda Display 1 ownership

The source-backed assessment in
[`cl-t111-civic-display-integration-46.md`](../research/display/cl-t111-civic-display-integration-46.md),
[`externaldisplay-host-flow.md`](../research/display/externaldisplay-host-flow.md),
and [`43t1-r4c-display-permission-signing-audit.md`](../research/runtime/43t1-r4c-display-permission-signing-audit.md)
already uses the preserved Honda system artifacts:

* Display 1 is an HDMI logical display at 800×480. API 17's HDMI display is
  discoverable in the Presentation category without the later
  `FLAG_PRESENTATION` bit.
* Mitsubishi's `ExternalDisplayOutService` selects a display context and owns
  three full-screen type-2006 `TYPE_SYSTEM_OVERLAY` roots. Its lifecycle creates,
  removes, and recreates those roots with service/display lifecycle events.
  Under the API-17 layer policy, ordinary application windows are below these
  overlays while the factory roots remain active.
* `ExternalDisplayApService` is a control/status Binder; the reviewed methods
  do not accept a View, Surface, frame, or H.264 payload. The exported
  `ExternalDisplayOutService` returns no Binder from `onBind`; its root and
  `addView` methods are in-process interfaces. HondaHack reaches these roots
  through in-process/Xposed integration, which is not a standalone-app API.
* The Civic developer reports a startup/exit signal that transfers cluster
  rendering ownership and then uses ordinary Android rendering. The post does
  not publish the signal contract, caller permission, service lifecycle, or
  warning arbitration, so this is prior art rather than an implementable Honda
  interface.

The standalone direction is plausible if a legitimate owner handoff releases
the Mitsubishi roots and allows a normal `Presentation` window on Display 1.
The current artifacts already suffice to rule out another Binder video-sink
search. No additional firmware, APK, ODEX, or framework extraction is needed
for the static conclusion. The remaining missing artifact is the supported
content-owner handoff contract (or the Civic prototype's public source), with
caller entitlement, normal-stop/process-death/display-removal behavior,
warning priority, and stock restoration. Runtime admission on this exact Honda
unit would still need separate evidence.

## Targeted code change and regression

* `R7C2RuntimeActivity` no longer calls whole-receiver `nativeDisconnect` when
  provider-scoped Type111 closure returns false or throws. It leaves the
  receiver and native Surface handle owned for later cleanup, reports
  `TYPE111_WITHDRAW_UNCONFIRMED=PRIMARY_PRESERVED`, and only marks/releases the
  stream handle after confirmed Type111 close. Its failure path now submits a
  Type110 unit and verifies primary continuity before reporting the
  unconfirmed withdrawal as a test failure.
* `authorized_media_provider_test` now attempts a stale Type111 withdrawal
  while a newer Type111 binding is active, asserts that neither stream is
  retired, and sends another Type110 access unit successfully.

Focused verification: `authorized_media_provider_test` compiled and passed;
`git diff --check` passed. The API-17 APK rebuild could not start because this
host has no Java runtime. The API-17 runtime receipt was also not available in
this checkout, so the added instrumentation failure-path assertion has not
been executed and no Android compile/runtime withdrawal result is claimed.

## Missing artifacts and next experiment

**No Honda system artifact is currently missing for static analysis.** The
existing APK/ODEX/framework/Binder corpus establishes the window and service
boundary. Do not request another full firmware extraction.

The shortest route to new receiver evidence is the authorized callback
contract above, followed by an offline adapter check against a documented
JMCS test endpoint: register a secondary identity, verify session-bound
negotiated format and stream identity, accept only supplied authorized access
units, retire Type111, and prove Type110 remains active. This must not invoke
vehicle services or change authentication.

The shortest route to new display evidence is first to obtain the Civic-style
owner-handoff source/contract or an OEM-supported equivalent. Only if it
defines a permissible ordinary-app path should a separate Level-3 proposal be
reviewed. That proposal must bind the exact Honda/firmware identity and
document owner approval, stationary Park/readiness, the precise normal handoff
and release actions, expected window/layer/lifecycle observations, intact
factory warning priority, stop conditions, independent recovery, and explicit
restoration. No ownership transfer, app installation, warning test, or
vehicle-session action is authorized by this campaign.

`safeForHonda() == false`.
