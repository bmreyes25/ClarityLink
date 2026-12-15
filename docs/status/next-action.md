# Current next action

This is the one authoritative active roadmap. The project goal remains the original Honda JMCS architecture with factory Type110 preserved. No vehicle work is authorized, and `safeForHonda() == false`.

## December 14 handoff

Keep the factory primary independent. The one-time offline CivicAltScreen port is recorded in [the qualification report](../../step-reports/CL-T111-CIVIC-QUALIFICATION.md) and built for API17/ARMv7, but its emulator run still produces zero primary Surface submissions and does not establish Clarity output. Its Clarity profile is disabled by default. The source remains local until the author's exact redistribution terms are confirmed. No deploy or vehicle operation is authorized.

The full source port builds, but the API17 software-emulator workload remains failed: six 640×400 secondary units produced one Surface submission and six 800×480 primary units produced none, before the timed soak. The independent 800×480/15 fps NVIDIA capacity probe used small Surfaces without CarPlay and does not prove the integrated path. Clarity's physical aperture/safe area and a valid session-backed `/info` primary descriptor remain unknown; the port profile is disabled. Do not treat Civic geometry or reported behavior as Clarity evidence. Keep deployment and persistence scripts unused. Confirm the source grant's public redistribution terms before publishing the branch. See [CL-T111-CIVIC-QUALIFICATION](../../step-reports/CL-T111-CIVIC-QUALIFICATION.md).


Astra owns the next check. Match the independent lab constructor to a versioned definition of identity, navigation role, units, geometry, features and timing. Test a valid input and a conflicting one against that definition before accepting .17. Keep the offline snapshot separate from registration.

The earlier full application control sent a request and received HTTP 200. The later worker observation sent no request. There is no demonstrated HTTP regression or new runtime defect to reproduce. Neither result establishes a receiver session.

Seek one version-matched, authorized declaration for obtaining an initialized session and borrowing the original primary configuration. Verify the borrow lifetime, invalidation on disconnect and release rules before writing an adapter. Reject a handoff that cannot preserve primary ownership. The [lab boot](../../tests/jmcs/arm_lab/README.md) and property-list round trip cover different questions and need no repeat for this dependency.

An [owner-only observation](owner-display-check.md) is optional if existing captures cannot resolve display continuity. It cannot supply the receiver contract.

## Campaign 82 — Architecture A only

[A3 — integration unavailable in current evidence](../architecture/receiver-advertisement-inputs.md#campaign-82--initialized-jmcs-boundary).
Qualify a supplier-supported handoff of the live session and borrowed primary configuration for this exact build. Freeze Architecture C. Resume adapter work only with documented ownership and lifetime. Earlier experiments below are historical.

## Campaign 81 — factory ownership and publication

**Decision.** Keep the original Honda receiver and hardware. Use the
[pinned Audi MHI2Q comparison](../../step-reports/CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md)
as the primary design reference. Transfer the division of responsibilities
between the factory session, optional stream and renderer. Škoda MHI2
informs teardown and navigation lifecycle. [Porsche MH2P](https://github.com/fifthBro/mh2p-cluster/tree/3210362c95f0cd94314becab946acb42179685e0)
informs decoder and composition separation. Civic Clusters informs Android
window handling only. None establishes Honda compatibility or a JMCS API.

| Responsibility | Architecture A target | Additional obligations if C owns the receiver |
|---|---|---|
| Connection, identity and disconnect | JMCS retains accessory transport, authentication and session lifetime | Supply an approved transport and provider, session establishment and complete disconnect handling |
| Center video and touch | Preserve factory Type110, surface and input mapping | Qualify primary decode, surface ownership, touch calibration and routing |
| Audio, microphone and Siri | Retain factory routing, focus and voice coordination | Integrate audio focus, output, capture, voice activation and interruption recovery |
| Steering controls and factory applications | Retain OEM input routing and application handoff | Integrate control events, focus changes and return to factory applications |
| Secondary navigation | Authorized JMCS extension supplies accepted Type111 to ClarityLink | Own secondary negotiation and bind it to the same authorized ingress |
| Reverse camera and warnings | Factory always preempts optional content | Prove both surfaces and input yield to factory priority |
| Failure and restoration | Withdraw only ClarityLink content and release its resources | Also restore center display, controls, audio and connection ownership |

**Reuse.** A needs an authorized owner adapter. The existing
honda_setup_bridge and honda_setup_transport model that boundary, without
proving a factory call. Share receiver_display_state and info_augmentation
where their contracts fit. Route admitted media through ReceiverGeneration,
AuthorizedMediaProvider, JNI, the existing MediaCodec path and
IndependentDisplayWindowHost with existing withdrawal and recovery.
These are intended connections. The guarded host still refuses deployment.
Keep the PlayPort session, inert media sink and synthetic owner in the C lab.
Do not introduce another decoder, window host or restoration path.

**Platform.** Use API 17 Bionic and 32-bit ARMv7, without assuming QNX ABI
compatibility. [Factory decoder evidence](../../research/honda/cl-factory-01/05-native-decoder-and-video-path.md)
supports MediaCodec. Validate NVIDIA secondary decode and Mitsubishi
composition independently. [Geometry evidence](../architecture/receiver-advertisement-inputs.md)
separates both logical modes, EDID timing and physical measurements.
The lab's 800×480 main and 640×400 secondary are fixtures. Negotiated video
pixels, physical navigation aperture, safe area and warning priority remain
unknown. No new production defaults or physical output claims.

**Publication experiment.** Can a running development session reflect
withdrawal on its next /info response? The pinned session retains a
private immutable config, and its builder reads cluster from that config.
Campaign 80 released the native object without updating the builder.
The [temporary compatibility copy](../../tests/jmcs/native/api17_compat.py)
now asks the [lab owner](../../tests/jmcs/native/ReceiverLifecycle.kt)
for a per-request snapshot. Only the matching session gets the dual
config after native registration checks. Revoke before native release.
Keep PlayPort's builder, plist codec and writer. No production API implied.

Use Campaign 79 dependencies and run
`python -m pytest -qs tests/jmcs/native/test_playport_api17_portability.py -k publication`.
Debug and release on Android 4.2.2 ARMv7 each ran five generations.
Two valid generations returned primary-only, then distinct 110/111
entries with the original primary, identical dual bytes after a stale
withdrawal, then the exact original response body after withdrawal.
Duplicate identity, invalid geometry and allocation failure each retained
primary-only bytes. All requests used loopback. DEX sizes were 7816056
and 7334928 bytes respectively with a 39268-byte JNI library in both.
The six Campaign 80 D8 warnings remain outside the demonstrated failure
paths. No new API 17 rendering defect was established.

This selects PlayPort's own lab descriptors. It does not serialize the
native descriptor, change SETUP features, cancel in-flight responses,
renegotiate a stream or establish receiver authority. No imported code or
binary is distributed. The next decision requires an authorized JMCS
contract for descriptor fields and validation (0.0.1.17), initialized
owner callbacks and lifetime (0.0.1.18), then a receiver-generated
stock/dual/restored comparison preserving Type110 (0.0.1.19).
Keep 0.0.1.16 accepted. C6 is separate. Do not repeat the lifecycle
experiment to answer these contract questions.

## Campaign 80 — primary continuity

Can the current receiver continue after losing its secondary display?
Campaign 79 threw on registration failure and added withdrawal before
session close to a reverse-order cleanup list. The native API already
allowed withdrawal while running. PlayPort's immutable cluster setting
still feeds its feature list, so releasing the native descriptor alone
cannot update a running session's advertisement.

Repeat Campaign 79 with the same guarded guest and dependencies.
The [Kotlin owner](../../tests/jmcs/native/ReceiverLifecycle.kt) now
omits a rejected cluster before creating the session. Between successive
loopback OPTIONS replies it retries a rejected registration or withdraws
a registered secondary. It then rejects a stale withdrawal and repeats
current-generation cleanup. Each of three replies must have status 200
and the new CSeq on the original socket. Check the same three workers,
no active or ended callbacks, intact primary and zero live secondary
fixture objects after removal. Alternate peer EOF and local shutdown.

Both Android 4.2.2 ARMv7 builds passed all eight recovery cases and
25 degraded starts paired with 25 valid restarts and live withdrawals.
Each measured cycle ended with 18 descriptors and no receiver workers.
Threads went 7 → 10 → 7. Descriptors went 16 → 18 → 23 → 18.
The 10-cycle RSS samples stayed within 13084–13288 KiB across both
runs. No progressive growth was evident over this interval.

| Measurement | Debug | Release |
|---|---:|---:|
| DEX / JNI bytes | 7811896 / 39268 | 7331772 / 39268 |
| Baseline to first primary readiness (ms) | 3867 | 3449 |
| 50 starts including three probes / shutdowns (ms total) | 4216 / 894 | 4499 / 832 |
| CPU ticks baseline to cycle 50 / five seconds idle | 729 / 2 | 829 / 2 |
| Final RSS KiB / used heap bytes | 13260 / 997296 | 13184 / 1284784 |

Timing includes extra exchanges compared with Campaign 79. These results
establish primary control continuity only. No media or display output.

D8's missing types map to Kotlin 2.4.20 JDK adapters (AutoCloseable,
Function, Supplier), Kotlin path helpers (SimpleFileVisitor and
FileSystemException) and bcprov 1.79 (PKIXRevocationChecker). javap
found no direct references to those types in Owner or ReceiverLifecycleKt.
Execution only qualifies the tested paths. Leave cryptographic behavior
unchanged and revisit compatibility when a required call reaches one.

### Critical path at 0.0.1.16

| Gate | Required input | Implementation and evidence after that input |
|---|---|---|
| 0.0.1.17 | Authoritative secondary fields, identity, geometry, capability and validation rules | Map the existing descriptor builder and test accepted and rejected configurations. |
| 0.0.1.18 | Supported initialization and ownership contract for a legitimate receiver | Bind generation, callbacks, withdrawal and release to that owner. |
| 0.0.1.19 | Receiver-owned publication and update interface | Compare stock, dual and restored output from that same initialized receiver, including unchanged Type110. |

Next, qualify an authorized receiver interface against these requirements.
Prefer Architecture A. For C, require explicit support for changing or
rebuilding immutable session configuration before claiming live publication.
No demonstrated API 17 defect blocks this decision. More OPTIONS cycles
cannot supply these contracts. Accessory transport and authentication
remain separate C6 dependencies. Genuine media and physical Honda display,
warning priority and restoration checks remain later gates. No deployment.

## Campaign 79 — integrated display ownership

Can the development receiver own two displays through restart and rollback?
Repeat the Campaign 77 command with NDK 23.2.8568313 in the same SDK.
The [owner](../../tests/jmcs/native/ReceiverLifecycle.kt) now passes one
immutable main/cluster configuration to PlayPort and the test-only JNI
bindings in the [ARM harness](../../tests/jmcs/native/arm_info_harness.c).
One caller owns the fixture pool. The native state borrows the primary
(800 × 480) and owns the optional lab descriptor (640 × 400, 30 fps).
The lab profile and identities are fixtures. Only OPTIONS runs on loopback.

The first startup is primary-only. Subsequent starts use a new 64-bit
generation. Existing receiver_display_state and info_augmentation checks
reject a duplicate UUID, invalid width and injected allocation failure.
The primary survives each rejection. Stale withdrawal cannot affect the
new owner. Reverse cleanup closes the session before native withdrawal,
checks the primary again and ends with zero live fixture objects. This
does not change a live session's immutable configuration.

The default build stopped with an illegal instruction. LLVM showed NEON
instructions absent from guest capabilities. Softfp with VFPv3-D16 and
size optimization passed after excluding the freestanding EABI shims
that conflicted with Android linkage. D8 still warns about newer Java
APIs including NIO and PKIX. Only exercised paths are qualified.

| Android 4.2.2 ARMv7 measurement | Debug | Release |
|---|---:|---:|
| DEX bytes / JNI bytes | 7810528 / 39268 | 7330684 / 39268 |
| Baseline to primary ready including identity (ms) | 6879 | 3375 |
| Identity phase (ms) | 4233 | 1950 |
| 50 dual starts / stops total (ms) | 2438 / 881 | 2451 / 1053 |
| CPU ticks from baseline to cycle 50 / during five seconds idle | 700 / 6 | 582 / 3 |
| RSS KiB baseline / ready / cycle 50 | 7640 / 12708 / 13248 | 7644 / 12628 / 13148 |
| VM heap bytes ready / cycle 50 | 1659360 / 953280 | 1659064 / 1227824 |

Both modes recovered from the five Campaign 78 faults and all three new
faults. Threads went 7 → 10 → 7. Descriptor counts went 16 → 18 during
identity setup, reached 23 ready and returned to 18 after every cycle.
Category counts excluding the transient directory handle gained one
urandom device and one system file through identity setup, unchanged at
cycle 50. This supports persistent runtime use without progressive growth
over the sample. Exact owners and longer-term memory behavior are unknown.

Next, exercise primary-only fallback after secondary registration failure
within the same owner, then verify the next generation can use both displays.
Keep the authorized interface requirements below separate. No authenticated
session, media admission, authoritative descriptor or advertisement was
demonstrated. No upstream code or binaries distributed.

## Campaign 78 — coordinated initialization

Can the development receiver answer control traffic and release resources
as one unit on Dalvik? Repeat the Campaign 77 command and inputs below.
Each D8 mode runs the listener regression and [coordinated owner](../../tests/jmcs/native/ReceiverLifecycle.kt)
in separate processes on the guarded Android 4.2.2 ARMv7 guest.

The owner creates a temporary identity once per process and a fresh
PairingStore, AirPlaySession and CarPlayMediaEngine with inert sink per
valid startup. Readiness requires a loopback OPTIONS 200 with matching
CSeq and three workers. ScreenStream and NtpClock listen independently
under that owner. No negotiated streams, pairing, accessory provider,
active session callback or media traffic. No private inputs or key output.

| Measurement | Debug | Release |
|---|---:|---:|
| Single DEX bytes | 7804764 | 7325688 |
| Baseline to first ready including identity (ms) | 4115 | 3667 |
| Identity phase (ms) | 2269 | 2148 |
| Mean start / stop over 50 cycles (ms) | 59.06 / 21.14 | 56.38 / 19.84 |
| Process CPU tick increase over roughly five idle seconds | 3 | 5 |
| RSS KiB baseline / ready / cycle 50 | 7104 / 12496 / 13068 | 7108 / 12500 / 12996 |
| Used VM heap bytes ready / cycle 50 | 1650416 / 1092216 | 1650128 / 1091336 |

Prefer release for further lab runs. It saved 479076 bytes without
shrinking classes. Timing includes checks and sampling overhead. Cold
measurements start inside main. Neither idle CPU nor sampled RSS gives
a decoder budget. Threads went 7 → 10 → 7. Descriptors rose from 16 to
18 during identity setup, reached 23 ready and returned to 18 after each
cycle. The two persistent descriptors are unattributed. No progressive
descriptor growth observed. Heap fluctuated and RSS samples at cycles
10–50 stayed between 12996 and 13124 KiB. No long-duration leak claim.

Alternate peer EOF and local close. Require one end notification per
constructed session, worker exit, TCP/UDP rebind and repeatable close.
Reject duplicate start. Both modes recovered immediately after each of
invalid width, occupied port, cancellation after UDP startup, injected
pre-launch stop and injected release exception. Reverse cleanup continues
after the exception. This tests single-owner rollback, not concurrent
cancellation or actual VM thread exhaustion.

All 60 adapted sources use JVM 8 output. Local inputs are Kotlin stdlib
2.4.20 (Apache 2.0), SLF4J API 2.0.20 (MIT, no provider) and bcprov-jdk18on
1.79 (Bouncy Castle license). Retain the provider for identity generation.
D8 warnings for newer library paths including java.nio.file, functional
interfaces, AutoCloseable and PKIXRevocationChecker remain unresolved
outside exercised paths. No APK, native library, modern UI, browser,
application server or second renderer needed for this test. Review GPL
and dependency distribution obligations before shipping anything.

**Next decision.** C6 requires a documented permitted accessory transport
and authorized authentication provider with lifecycle and error contracts.
Until then keep active JMCS preferred. The Audi and Škoda comparisons
below motivate distinct presentation ownership and explicit restoration.
Keep existing descriptor and SETUP logic separate until genuine receiver
callbacks establish invocation, confirmation and withdrawal. After C7–C8,
map stream configuration, generation and cancellation to ReceiverGeneration
and AuthorizedMediaProvider before existing JNI, NVIDIA MediaCodec and
IndependentDisplayWindowHost. Preserve admission checks. No adapter yet.

Factory parity requires separate validation of center surface and touch
coordinates, cluster geometry, audio focus and AudioTrack routing,
AudioRecord permission and routing, OEM controls and app handoff.
Camera and warning preemption must supersede both surfaces and disconnect
must restore stock ownership. The guest proves none of those contracts.
No vehicle collection is warranted for C6.

## Campaign 77 — offline Architecture C feasibility

**Question.** Can the complete protocol source build against API 17 and
run concurrent screen and timing listeners through repeated shutdown?
The owner authorized independent receiver research offline. Active JMCS
remains preferred and installed factory software stays untouched.

**Repeat.** Use [the guarded ARM lab](../../tools/legacy_api17_armv7_lab.py)
and set CL_JMCS_API17_ARM_RUNTIME_SERIAL to its owned guest. Point
CL_PLAYPORT_FULL_SOURCE at the unmodified GPL-3.0 checkout pinned below.
Use JDK 25, kotlinc 2.4.20, SDK platform 17 and build tools 36.1.0.
Set CL_KOTLIN_STDLIB, CL_BCPROV and CL_SLF4J_API to the stdlib 2.4.20,
bcprov-jdk18on 1.79 and slf4j-api 2.0.20 jars. Run
`python -m pytest -qs tests/jmcs/native/test_playport_api17_portability.py`.
The test verifies a digest covering all 60 source files and adapts only
temporary copies. No upstream binaries or identities are distributed.

**Result.** The source errors below cleared. API 17 rejected the IPv6
wildcard bind, so this development build confines the tested listeners
to IPv4 loopback. TCP keepalive uses system timers. Standalone Dalvik
lacked the framework elapsed-time native binding, so use monotonic JVM
time and process CPU ticks. One ARM run of the 7,790,728-byte DEX took
2,600 ms through first startup including compatibility checks, 3,285 ms
total and 186 CPU ticks. End JVM heap usage was 970,120 bytes. These
are guest probe measurements, excluding VM launch and DEX installation.
After warmup, all 12 cycles rejected duplicate timing startup, ended
both workers, rebound both ports and retained 16 open descriptors.
The probe also checks leap day, signed division, unsigned formatting,
strict Base64 rejection and socket closure.

**Limits and decision.** Six additional classes loaded without initialization.
SLF4J used its no-provider fallback. D8 warns about newer Kotlin JDK and
Bouncy Castle PKIX APIs. The unexecuted paths need separate verification.
The desktop server and browser are absent. No accessory authentication,
phone connection, media decode or Type111 delivery occurred. The next
decision depends on a legitimate accessory transport and authorized
authentication provider plus real interface binding and disconnect behavior.
Prefer the existing media provider, JNI and NVIDIA decoder for authorized
video. Factory parity requires supported center and cluster presentation,
audio focus, microphone, touch, steering controls, app coordination, camera
and warning preemption, and stock restoration on disconnect or failure.
No factory ownership change is approved. Keep **0.0.1.16** and
`safeForHonda() == false`.

## Historical receiver strategy after Campaign 76

**Decision.** Pause work that assumes an independent receiver can publish
into an active JMCS session. The factory constraint applies to session
ownership as well as hardware. A separate source receiver can remove the
JMCS software dependency only by taking responsibility for the phone
connection or through explicit delegation. No such delegation is evidenced.
Leave 0.0.1.16 accepted. Resume this route only when a new input changes
who can build or operate the session owner.

**Experiment.** Can the entire [PlayPort protocol module](https://github.com/youcci/playport/tree/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol)
compile against API 17 without the desktop server? The earlier local set
omitted three authentication client sources. Verify all 60 Kotlin blobs
against the pinned Git tree. Compile source only, without identities or
network execution. With Kotlin 2.4.20, JDK 25 and CP containing Kotlin
stdlib 2.4.20, bcprov-jdk18on 1.79 and SLF4J API/simple 2.0.20, run from
the pinned checkout with OUT pointing at a private temporary directory.

```sh
kotlinc -no-stdlib -no-reflect -jvm-target 1.8 -cp "$CP" protocol/src/main/java -d "$OUT/host.jar"
kotlinc -no-stdlib -no-reflect -jvm-target 1.8 -no-jdk -cp "$CP:$ANDROID_HOME/platforms/android-17/android.jar" protocol/src/main/java -d "$OUT/api17.jar"
```

The host control compiled. API 17 reported errors in 15 files including
cascading diagnostics. Socket classes fail Closeable assignments and
AutoCloseable is unavailable. Other failures include JDK extended socket
options, unsigned formatting, floor division and remainder, java.time,
computeIfAbsent, StandardCharsets and Base64. Targeting Java 8 bytecode
alone cannot provide these APIs. This is a source compatibility test.
Desugaring, library runtime compatibility, DEX, ARM resource limits and
the complete application remain untested by this experiment.

**Alternatives and exit criteria**

* For an authorized factory source build, reuse the Campaign 73 writer
  lifecycle and existing ClarityLink display logic. Require a stock build
  first, then verify one committed publication, cancellation during a
  pending write and primary continuity. [Native inventory](../../step-reports/CL-JMCS-NATIVE-41.md)
  explains why debug types alone cannot reproduce that build.
* For independent ownership only, port socket cleanup, time and platform
  services across the entire protocol module. The [desktop server](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/server/build.gradle.kts)
  adds Ktor, Netty, WebSockets and discovery. Omit the browser stack.
  Supply compatible discovery, accessory transport, legitimate authentication,
  audio, microphone, input, primary presentation and recovery. Require a
  complete API 17 build and ARM startup/shutdown before considering
  authorized phone testing. No ownership change is approved.
* [NexusCP](https://github.com/ztecjo/NexusCP/blob/ea4e9a57a7070b6360c8f61e77fcc3cc9631ab31/build.gradle.kts)
  starts at API 24 with Compose, AndroidX, JmDNS and Bouncy Castle.
  A competing port warrants work only if its headless core can clear the
  same build and lifecycle criteria with fewer platform replacements.
  Neither GPL source tree establishes accessory authorization.

The Audi and Škoda adaptations retain a platform-specific owner connection.
Porsche and Civic presentation work can inform downstream rendering.
None supplies an owner connection for this Honda. Further display or
codec work cannot decide between the two ownership models.

## Campaign 76 — can the ARM producer feed Dalvik directly?

**Method.** Repeat Campaign 75 below with ANDROID_NDK_HOME set to r23c.
Use a fresh pytest temporary directory. The framing test now builds a
softfp/VFPv3-D16 JNI library and loads it beside the DEX. The
[bridge](../../tests/jmcs/native/lab_jni.c) shares the fixed ARM harness.
It copies the borrowed tree once into ordinary Java collections inside the
synchronous callback. Dalvik encodes after native teardown. The count return
still checks native ownership. No host plist feeds this path. The old host
fixture remains an independent control. The existing media JNI handles a
different representation and stays untouched.

**Observation.** The 32,080-byte DEX recovered the 520-byte response at
570 splits and the host control at 558. Host plistlib checked primary UUID,
physical and pixel sizes, nested safe area and 30 fps. Across 33 successes
and 32 forced export rejections the first snapshot stayed stable. Stale and
unaccepted calls never reached export. Each run checked termination, one
callback, zero live test objects and zero ownership errors. See
`test_playport_api17_framing0/lab-state.json` under pytest's run directory.
483 of 1024 monotonic pool slots were used per full harness at peak. This
includes setup and controls and cannot estimate receiver RSS or decoder load.

**Decision.** Keep serialization independent of composition. The
[Škoda and Audi references](../../step-reports/CL-T111-RECEIVER-LIFECYCLE-INTEGRATION-73.md)
share GEN2 lineage with platform-specific presentation. The GPL
[MU0678 adaptation](https://github.com/joeyQuery/MHI2-altScreen/tree/6ff7ca40107fb27126fef7fb0c5023252d610871)
also credits Škoda. Test failure and recovery separately from display
readiness. [Jamespan](https://github.com/jamespan/mib2-carplay-rgi-altscreen/tree/404ccc23450e385a0183d37fc93677a0c9a5637d)
combines [video](https://github.com/yuedizhibo/MHI2Q-CarPlay-AltScreen/tree/bab2b658c3ef1ea11ba2686499bf38ce032fd609)
and [GPL guidance](https://github.com/luka-dev/mib2q-carplay-rgi/tree/37b4e8913d0c52cc327a3bf1787bebb41a4024af).
Keep guidance out of the codec dependency set. Video has mixed terms
including PolyForm Noncommercial with additional restrictions. Combined
reuse rights are unclear. No comparative code or binaries were imported.

**Next input.** A supported initialized receiver callback with documented
ownership, writer completion and cancellation would let us test Campaign 73
selection against a real owner. The fixture proves neither writer delivery
nor concurrent sessions. No new Honda collection proposed. Existing mapped
dependency and lifecycle records (0.0.1.12 and .15) cannot supply that
contract. Display topology and media availability matter at presentation.
Memory totals and historical crashes cannot identify a valid callback.
No new failure warrants crash collection. Avoid broad reports and private
memory. Modern Android diagnostic flags remain unverified on this unit.

## Campaign 75 — software only, original head unit

**Question.** Does a modern receiver app's Android minimum also apply to its
control framing and binary plist codec?

**Experiment.** The [opt-in test](../../tests/jmcs/native/test_playport_publication.py)
builds only RtspMessage, BplistCodec and Bytes from the [pinned GPL-3.0
PlayPort source](https://github.com/youcci/playport/tree/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/src/main/java/com/shilapi/xcertplay/airplay).
No upstream code is vendored. The existing sanitized macOS CoreFoundation
harness supplies a 508-byte lab response. The [Dalvik probe](../../tests/jmcs/native/PlayPortApi17Probe.kt)
frames OPTIONS and GET replies in memory. On the API 17 ARMv7 emulator,
all 558 cuts before completion of reply two yielded only reply one. Resuming
returned the matching sequence and exact body. Host plistlib independently
compared the guest's re-encoded values with the original.

D8 packaged unused Java 8 library paths and warned about unavailable APIs.
R8 first rejected missing annotation types. Adding JetBrains annotations
as a build library allowed shrinking without suppressing diagnostics.
The final probe DEX was 30,968 bytes. The existing native ARM producer
ran separately with its test encoder. No Android JNI connection between
these two runs, authenticated session or receiver publication is implied.

**Repeat.** Use the guarded legacy ARM guest and Campaign 73 host tools.
Set CL_JMCS_API17_ARM_RUNTIME_SERIAL to the owned guest, CL_PLAYPORT_SOURCE
to the pinned source root, CL_KOTLIN_STDLIB and CL_JETBRAINS_ANNOTATIONS
to the 2.4.20 and 23.0.0 jars respectively. With SDK build tools 36.1.0,
run `python -m pytest -qs tests/jmcs/native/test_playport_publication.py -k framing`.

**Decision.** Keep JMCS as owner and retain its existing writer. The portable
codecs require neither a full app port nor a new C++ parser for this test.
An independent software receiver would change active ownership and remains
outside scope. The [Porsche comparison](https://github.com/fifthBro/mh2p-cluster/tree/3210362c95f0cd94314becab946acb42179685e0)
supports separating decoding and restoration from receiver selection.
Keep the existing NVIDIA and display paths. No result requires added hardware.
The next implementation needs a supported owner call as described below.
Moving the same components between libraries cannot supply that call.

## Campaign 74 — JMCS integration blocked at 74A

Could the receiver consume a second display as configuration and keep the
entire response path private? Compare the input that determines the **number**
of published displays with inputs that only set fields on one display.

* In GPL-3.0 NexusCP, an [optional cluster](https://github.com/ztecjo/NexusCP/blob/ea4e9a57a7070b6360c8f61e77fcc3cc9631ab31/src/main/java/com/ztec/cplay/airplay/AirPlayConfig.kt#L39)
  controls both [a second entry](https://github.com/ztecjo/NexusCP/blob/ea4e9a57a7070b6360c8f61e77fcc3cc9631ab31/src/main/java/com/ztec/cplay/airplay/AirPlayInfoPlist.kt#L41-L44)
  and [feature selection](https://github.com/ztecjo/NexusCP/blob/ea4e9a57a7070b6360c8f61e77fcc3cc9631ab31/src/main/java/com/ztec/cplay/airplay/AirPlaySession.kt#L460).
  This source comparison establishes a smaller input contract in its own
  receiver. Its [API 24 minimum](https://github.com/ztecjo/NexusCP/blob/ea4e9a57a7070b6360c8f61e77fcc3cc9631ab31/build.gradle.kts#L30)
  excludes the app on API 17. A port would still own a separate session.
* The reviewed [Honda settings](../../research/carplay/honda-screencopymain-property-sources.md)
  populate one primary. The [display property branch](../../research/carplay/copy-displays-indirect-calls.md)
  appends once and bypasses the generic property fallback.
  [Response construction](../../research/carplay/honda-server-info.md) passes the
  result onward unchanged. Even granting every reviewed setting as an input,
  none can add an entry while retaining the original. Combining these inputs
  with a close notification cannot change that result.

Keep factory ownership as in the [Audi and Škoda comparison](../../step-reports/CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md).
Resume only with a supported, version-matched way for JMCS to consume an
additional display before encoding or select a contributed response as in
[Campaign 73](../../step-reports/CL-T111-RECEIVER-LIFECYCLE-INTEGRATION-73.md).
The owner can keep the session private. Verify stock, contribution and
withdrawal on one connection, correlate peer receipt and cancel pending
work on close. Until then 74B–E remain untested. No new vehicle capture
or companion change is indicated.

[Campaign 72](../../step-reports/CL-T111-RECEIVER-INTEGRATION-72.md)
separates session closure from child admission and delivery. The first usable
JMCS input can be a scoped owner callback. It need not expose a raw pointer,
a writable stock response or the entire SETUP handler. For a supported close
callback, bind its lifetime to the prepared parent on the owning queue.
Test an unrelated close, the matching close before commit and late delivery.
Never enable a child from a generic flush, USB event or display state.

The reviewed JMCS interfaces lack even that correlated close subscription.
A separate public receiver cannot act for JMCS. The Campaign 71 response
copy is reused unchanged.

Campaign 69's geometry-bearing secondary descriptor remains in the existing
lab builder; it does not need a Honda-prewritten Type111 constructor. Campaign
70 reconciled the prior CarPlayService, ExternalDisplay, JMCS proxy, and
receiver-layer evidence against the same-session integration requirements.
The checked Binder APIs provide app/display coordination, but no native
session handle, mutable `/info` or SETUP contribution point, or Type111 media
ownership. The ExternalDisplay window owner is in-process only. The existing
`libcarplay_proxy` screen record is singleton and stock-owned, so it is not an
additive hook. See the [Campaign 70 decision](../../step-reports/CL-T111-FACTORY-RECEIVER-INTEGRATION-70.md).

This closes the reviewed CarPlay/ExternalDisplay service route for same-session
integration. It does not mean Honda must already implement Type111: ClarityLink
already owns the lab-side descriptor, advertisement, SETUP, transport and media
components. What is missing is a supported, authorized call-in boundary that
lets them run under JMCS's real session and contribute before response
serialization. The Audi/Škoda precedent supports this owner arrangement, not
their QNX ABI or hooks. Do not implement an adapter against synthetic Binder
objects or repurpose display control as receiver authority.

For full integration, map the version-matched JMCS contribution contract
to the existing owner API. Verify the original primary, accepted capability,
publication before serialization, withdrawal and child teardown independently.
No ordinary Honda lifecycle capture can supply the missing development contract. Keep production policy disabled,
accepted version at **0.0.1.16**, and `safeForHonda() == false`. Step 4 still
requires genuine initialized receiver output, primary continuity, supported
withdrawal, primary-only restoration and meaningful negative controls.

# Campaign 65 — receiver-side advertisement engineering

**Current result:** Step 1 input specification is published at **0.0.1.16**.
The prior current-status record already uses 0.0.1.15 for an earlier evidence
iteration; preserve that history. Continue the sequence as follows:

| Step | Checkpoint | Current state | Acceptance gate |
|---|---:|---|---|
| 1. Authoritative receiver input specification | 0.0.1.16 | Complete as a bounded input inventory; production semantics remain unavailable | Identify every required input and provenance; separate known values from unknown production rules |
| 2. Secondary descriptor factory | **Open; 0.0.1.17 not assigned** | Concrete lab-only builder now carries physical/logical geometry and a validated ViewArea/SafeArea through the existing owner path; production construction remains disabled | Demonstrate that the independently authored descriptor is compatible in a genuine initialized receiver/iPhone session with accepted geometry and preserved Type110. Honda need not have a preexisting Type111 constructor. |
| 3. Initialized receiver integration | 0.0.1.18 | Not established; reviewed CarPlay/ExternalDisplay Binder route does not provide it | A supported, authorized, version-matched contribution boundary providing live session/generation, primary ownership, accepted capability, pre-serialization publication/withdrawal, and child teardown. This may be a documented API/plugin, authorized build integration, or another supported callback; source delivery itself is not a prerequisite. |
| 4. Receiver-generated secondary advertisement | 0.0.1.19 | Not established | Actual authorized receiver output, unchanged primary, supported withdrawal, restored primary-only output, and negative control |

The single authoritative input specification is the
[receiver advertisement input specification](../architecture/receiver-advertisement-inputs.md).
Campaign 66 added project-owned comparative construction and Campaign 69
extended it with geometry-derived ViewArea/SafeArea serialization. The latest
accepted numerical checkpoint remains **0.0.1.16**; lab construction does not
satisfy production Step 2. Production compatibility must be established from
the actual JMCS/iPhone session and a legitimate contribution/withdrawal
boundary. Keep inferred field names and lab policy separate from Honda claims;
do not require that Honda itself previously implemented Type111 construction.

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
