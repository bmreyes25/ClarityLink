# Receiver secondary-display advertisement inputs

**Status:** Campaign 65 Step 1; development checkpoint 0.0.1.16. This is a
bounded implementation input specification. It does not define production
Honda protocol semantics or authorize receiver modification.

Provenance classes: **A** verified Honda evidence; **B** verified comparative
receiver evidence; **C** authoritative development specification; **D**
engineering inference; **E** unavailable. “Available” means available to a
project-owned offline implementation; it does not imply authority to change the
Honda receiver.

| Required input | Provenance and evidence | Sufficient for implementation? | Existing project representation / missing input |
|---|---|---|---|
| Receiver initialization and live session identity | **A:** reviewed JMCS initialization/session path and bounded original receiver runtime establish the stock process and session-construction path. **E:** no authorized source/API exposes a live initialized session to ClarityLink. | No, for receiver integration. | `CLInfoSessionView` and generation fencing model the input. An authorized call site and session-lifecycle callback are missing. |
| Receiver-owned primary display array, descriptor, identity, and ownership | **A:** the inspected Honda builder obtains the main Screen and constructs one descriptor; the receiver owns the factory primary. **E:** no supported extension input hands that exact live object to ClarityLink. | Partial: preservation rules are implementable; integration is not. | The existing owner context holds borrowed primary references and preserves array entries unchanged. No second copy of primary state is needed. |
| Secondary display identity and Navigation role | **A:** no Honda secondary descriptor/role source was established in the reviewed builder. **B:** pinned comparative receivers use separate identities/roles, with platform-specific schemas. **D:** ClarityLink requires an identity distinct from every primary entry and a Navigation role. | No production descriptor values. Structural validation is implementable. | `receiver_display_state` holds an internal role and rejects aliasing. Production identity/role encoding requires the Honda schema and owner constructor. |
| Physical display properties | **A:** Android Display 0 and 1 each report 800×480; the recovered EDID prefers 1280×720@60; a 174×104 mm measurement was reported; historical local configuration contains 153×92 mm. | No, for Type111 geometry. | Values are separate observations, not interchangeable negotiated geometry. The state stores physical dimensions but requires an authoritative configuration. |
| Logical geometry and Navigation presentation region | **A:** Android logical modes and EDID timing are observed. **E:** negotiated Type111 geometry and exact Navigation aperture are not established. | No production configuration. | `CLReceiverDisplayGeometry` stores physical, logical, and presentation rectangles separately and validates bounds. It does not provide their values. |
| Supported capabilities | **A:** the phone proposed `altScreen`/`viewAreas` in a bounded session; this is proposal evidence only. | No, for Honda support/advertisement. | Existing state has separate supported and accepted masks. An authorized Honda capability producer is missing. |
| Accepted capabilities | **A:** inspected Honda SETUP handling and sessionless `/info` do not establish Type111 acceptance; **B:** the pinned 43P comparative session records accepted `altScreen` and `viewAreas`. | No, for Honda eligibility. | Existing gate fails closed unless the receiver owner supplies accepted state for the same live generation. The comparative result cannot stand in for it. |
| Descriptor schema, construction authority, and validation rules | **A:** Honda’s reviewed builder copies its one main Screen into a descriptor; no second-display constructor or complete production Type111 field contract was found. **B:** xcertplay/other receiver schemas are platform-specific. **C:** no authorized Honda/Mitsubishi SDK or version-matched development specification is present in the checkout or identified USB project inputs. | No, for production construction. | The existing factory/validator callbacks are the boundary, not the implementation. Do not invent Honda field names or values. |
| Advertisement publication and serialization | **A:** original sessionless `/info` serializes a stock dictionary without `displays`; the reviewed initialized-session response path has not been observed. | No, for initialized receiver publication. | Existing augmentation preserves primary descriptors in a lab-owned response object. An authorized receiver call site before serialization is missing. |
| Withdrawal and session termination | **A:** receiver lifecycle/finalizer paths are documented statically; no supported callback into ClarityLink is established. **B:** comparative receiver shutdown does not define Honda semantics. | Project lifecycle yes; receiver integration no. | Existing state withdraws the secondary and clears on termination. A same-session owner callback and publication restoration point are missing. |

## December 14 evidence and limits

**Question.** Which compatibility barriers remain after the stock round trip and guest startup? Compare the following private records by label. Keep originals, digests, restricted experiments and logs in the USB archive.

| Record | Observation and decision |
| --- | --- |
| Stock inventory and Campaign 43 image | Stock copies match the archived source. The two distinct development candidates match their manifests. No acquisition needed. DWARF diagnostics limit individual type inferences. Campaign 43 matched return, pointer behavior and 42 normalized observations in isolation. |
| Gemini technical and comparative reports | The reported AirPlay source label matches the [Audi reference](https://github.com/kamgurgul/mib2q-carplay/tree/07bc417cf03c9cb49d79334cef9e440ecb9c85f2) at 210.81. This does not identify a formal Apple release or establish ABI parity. The Honda analysis places receiver and MediaCore functions together on Android/Bionic. Audi uses different component boundaries on QNX. Retain the division of responsibilities only. |
| Private bridge run 4 | The archived run records a 257-byte stock plist, 488-byte lab candidate and byte-identical 257-byte restoration. It reports preserved primary content, stock parsing and duplicate rejection. This is serialization evidence only. |
| Loopback and virtual module consoles | Loopback allowed dispatch and application startup to progress, corroborating the earlier startup control. Foreign modules failed kernel version checks. The [new lab](../../tests/jmcs/arm_lab/README.md) qualified a synthetic interface, sockets and Binder v7 with built-ins. Thread presence cannot establish a ready receiver or session. |
| Owner correspondence with Alex, [Clusters](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) | Civic navigation and music gadgets reportedly use a head-unit video feed and a secondary Android window. Closing restores factory content. The developer reports cluster-local warnings and root for bus data only. Neither observation qualifies Clarity behavior. Avoid the complete app given reported leaks and crashes. Adaptation with attribution was offered, but confirm redistribution terms before copying. No code imported. |

The private provenance index belongs with the Gemini reports and patch backups. The working diff after those backups supplied the actual changes. Keep factory audio, authentication and primary responsibilities unchanged. Require a supported owner handoff before integrating. Test the fixed navigation region first. No new audio or resize work is required.

## Evidence records and component boundaries

- Honda native receiver and proxy ownership: [CL-FACTORY-01 M2 native
  receiver/video path](../../research/honda/cl-factory-01/05-native-decoder-and-video-path.md)
  and [sanitized CarPlay receiver architecture](../../research/honda/cl-factory-01/03-carplay-receiver-architecture.md).
  The CarPlay UI is a shell; the long-running receiver service loads the native
  stack. The reviewed screen callback registration is singleton. This locates
  current ownership; it does not make legitimate source integration impossible.
- Factory Navigation and display ownership: [Navigation
  architecture](../../research/honda/cl-factory-01/06-navigation-architecture.md)
  and [ExternalDisplay architecture](../../research/honda/cl-factory-01/07-externaldisplay-architecture.md).
  The factory cluster route carries structured turn-by-turn data into an
  ExternalDisplay render host on logical Display 1. It is separate from the
  CarPlay video descriptor path and does not establish an arbitrary-frame
  extension point, safe-area geometry, or warning/restoration contract.
- Honda primary descriptor field limits: [Step 43A
  differential](../../step-reports/43a-honda-info-type111-differential.md)
  and [Step 43B property-source
  trace](../../step-reports/43b-screencopymain-property-source-trace.md).
  The latter traces one `ScreenCopyMain()` projection; several field meanings
  remain unknown. Do not infer a Type111 schema from xcertplay.
- Comparative phone/receiver observation: [Step
  43P](../../step-reports/43p-current-ios-type111-oracle.md). It establishes a
  Type111 negotiation only for that separate experimental receiver. Its
  accepted features and synthetic geometry are not Honda capability state or
  descriptor values.
- Supplier/development authority: [CL-54 compatibility
  review](../../step-reports/cl-54-receiver-compatibility-authority.md) did not
  establish an applicable receiver upgrade, supported Honda extension, or
  same-session Type111 delegation in the public sources reviewed. The preserved
  private Honda archive describes the shipped build; it is not an authorized
  source build or receiver SDK.

These records cover CarPlayService and registered-library relationships,
NativeVideoLib, HMCTRT configuration, production logical-display diagnostics,
and separate EDID/physical measurements. Raw proprietary artifacts and private
diagnostic captures remain on the USB archive.

## First-principles decision

The existing architecture does not need another primary descriptor owner,
session manager, or lifecycle component. It already models ownership and
validation once and keeps primary references borrowed. Independent secondary
representation can be implemented from comparative protocol evidence, as
Campaign 69 demonstrates. Production compatibility remains a separate question:
an authorized JMCS integration boundary must provide initialized-session
inputs, legitimate capability state, publication, and withdrawal points, and
the resulting representation must be accepted by the actual receiver/iPhone
session. Honda need not have authored Type111 construction beforehand. Static
inspection of the preserved receiver, a generic API 17 build, or repeated
sessionless requests cannot establish that legitimate session connection.

## Step 2 production factory feasibility and lab implementation

Honda-specific descriptor construction remains impossible to claim from the
available inputs. That does not mean Honda must already contain a Type111
constructor: independently written Type111 behavior is a project goal. Keep
general secondary-display representation, project-authored functionality, and
Honda receiver/session compatibility as separate evidence questions. The
reviewed Honda field insertion path selects one primary Screen and does not
establish a second-display publication call site or its semantics.

Campaign 66 implemented a separate, explicitly selected
`CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR` path inside the existing
`receiver_display_state` owner. Campaign 69 extends that existing builder using
already validated geometry: physical dimensions, one full logical ViewArea,
and a nested SafeArea mapped from the presentation rectangle. The shape is
informed by the pinned comparative iOS/RGI implementation and the existing
ClarityLink host model; it is not represented as a Honda descriptor contract.
The builder revalidates every field, including nested geometry and array
ownership, then uses the existing primary-preserving publication path. This is
new independently authored protocol-informed lab functionality. It does not
establish Honda wire compatibility, JMCS session participation, accepted
capability provenance, or a receiver publication call site.

The missing inputs can legitimately come from one of these authorized sources:

1. Honda or Mitsubishi's receiver supplier/integrator, with written approval
   covering the exact HMCTRT / firmware 1.F1A2.45 applicability and a supported
   source build or receiver extension contract.
2. A licensed, version-matched receiver SDK/source package supplied through
   that authorized integration channel, documenting initialized-session data,
   primary ownership, Type111 descriptor fields and their types, descriptor
   construction/validation, accepted capability state, publication ordering,
   withdrawal, and session cleanup.
3. Apple CarPlay Communication Plug-in R15/MFi technical material available to
   an authorized program participant, for general protocol requirements only.
   Apple protocol documentation cannot establish Honda's implementation,
   supplier ABI, or target-specific geometry by itself.

No such package or authorized access path is present in the repository or the
identified USB development inputs. The public [CL-54 compatibility review](../../step-reports/cl-54-receiver-compatibility-authority.md)
records the same bounded supplier dependency and the evidence required to
change it. Do not request another broad firmware/software collection or use
comparative receiver fields as a substitute.

## Campaign 65 status

| Step | Project-owned status | Evidence level | Remaining dependency | Checkpoint |
|---|---|---|---|---|
| 1. Authoritative input specification | Specified, production semantics explicitly incomplete | A/B evidence reconciled; no C specification available | Authorized version-matched receiver development specification | 0.0.1.16 |
| 2. Secondary descriptor factory | Lab-only concrete builder and validator now reuse owner state and advertisement copy; production constructor remains disabled | Host ASan/UBSan, API17 ARMv7 compile and Unicorn execution; native companion ELF build | Honda descriptor schema/role, authoritative geometry and owner construction/validation contract | **Open; 0.0.1.17 not assigned** |
| 3. Initialized receiver integration | Not implemented | No authorized receiver integration | Source/SDK call site, initialized session input and lifecycle notifications | 0.0.1.18 |
| 4. Receiver-generated advertisement | Not implemented | No receiver-generated initialized-session output | Authorized publication/serialization and withdrawal contract | 0.0.1.19 |

The existing 0.0.1.15 record is retained as historical evidence. Campaign 65
uses the next available sequence; these are engineering checkpoints, not vehicle
readiness or production releases.

## Campaign 82 — initialized JMCS boundary

**A3 — unavailable in current evidence.** Can the original initialized
receiver own an optional secondary registration without surrendering Type110?
The test was whether an existing, authorized definition for MY16ADA HMCTRT
1.F1A2.45 supplies even the first handoff — a live owner and a valid borrow
of its primary configuration. A matching declaration with documented lifetime
would reopen adapter qualification. No such definition was identified.

### What editability established

| Operation | Record and environment | Evidence and limit |
|---|---|---|
| A–B. Recover and examine | [40](../../research/native/cl-t111-jmcs-direct-40.md), archived ARM32 Android ELF and DWARF | Recorded identity and static structure. Neither supplies a development API. |
| C. Edit an offline copy | [42](../../research/native/cl-jmcs-native-42.md), private offline reproduction | Recorded deterministic candidate and unchanged original. No vendor rebuild or installed change. |
| D. Build and load project code | [41](../../research/native/cl-jmcs-native-41.md), NDK r23c ARMv7/API 17, then [42](../../research/native/cl-jmcs-native-42.md), isolated ARM guest | Static import checks followed by separate loader evidence. Reuse the target toolchain. No receiver ABI guarantee. |
| E. Link a supported receiver interface | [Compatibility review](../../step-reports/cl-54-receiver-compatibility-authority.md) and current input inventory | Unavailable. Platform linkage establishes no supplier contract. |
| F. Execute modified code | [43](../../research/native/cl-jmcs-functional-integration-43.md), ARMv7 QEMU with archived linker | Actual isolated JMCS routine called project code. No supplier development build or full service startup established. |
| G. Join an initialized owner | Same probe | Unverified. A synchronous dictionary borrow expires at return. No registration right or session lifetime follows. |
| H. Preserve stock behavior | Same paired runs | Equivalent returned fields for the tested routine only. Full primary operation, withdrawal and shutdown remain untested. |

Offline archive check — compared the two saved Campaign 43 candidates
byte for byte and compared the ordered field, numeric and UUID observation
records in both saved runs. Candidates matched. All 42 observations per
image matched and three callback returns matched pointer and success status.
This verifies the archived comparison without replaying either executable.
The comparison method is reusable for primary preservation.

### Minimum contract and qualification

The [factory application](../../research/honda/cl-factory-01/03-carplay-receiver-architecture.md)
and [native binding](../../research/honda/cl-factory-01/05-native-decoder-and-video-path.md)
records describe one sink. [43A](../../step-reports/43a-honda-info-type111-differential.md)
and [43B](../../step-reports/43b-screencopymain-property-source-trace.md)
trace primary construction and serialization. These static observations
cannot grant extension rights. The [Audi comparison](../../step-reports/CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md)
supports separating optional resources from factory ownership.
[67](../../step-reports/CL-T111-NATIVE-PRODUCER-RUNTIME-67.md) and
[81](../status/next-action.md#campaign-81--factory-ownership-and-publication)
supply project execution evidence only.

The table separates implemented project operations from missing supplier
inputs. No row has a qualified public or supplier binding for this build.
Source names refer to [the native implementation](../../src/claritylink-jmcs/native).

| Decision | Existing evidence and independent work | Smallest decisive input or test | Owner and pass condition |
|---|---|---|---|
| Ordinary startup | Worker startup and a prior application-only HTTP response cover different endpoints. | Only the earlier control issued a request. | No HTTP regression established. Require a new failure observation before repeating startup. |
| 0.0.1.17 configuration | Local validation rejects absent primary identity. Production field meanings remain unverified. | Check a versioned definition against one valid and one conflicting descriptor. | Astra verifies identity, units, role, geometry, features, timing and ownership with an authoritative validator. |
| 0.0.1.18 ownership | Lab callback withdrawal defers release. No live borrow is established. | Review an authorized session callback or equivalent owner API and its lifetime guarantees. | Astra identifies a matching handoff and revocation rule or records the missing operation. Acceptance requires live execution. |
| 0.0.1.19 publication | Local restoration preserves primary data. Receiver selection is unresolved. | With the owner bound, withdraw during one outstanding write. | Astra verifies completion, unchanged Type110 and receiver-generated primary-only restoration. |
| Peer delivery | Synthetic media tests qualify local consumers only. | Observe authorized peer acceptance and separate navigation frames with primary active. | Astra verifies independent iPhone-origin Type111 delivery before claiming the proof of concept. |

| Operation | Implemented project consumer and invariant | Missing authority and decision |
|---|---|---|
| Begin and borrow | receiver_display_state begins with a nonzero uint64_t generation. CLInfoSessionView borrows displays and profile. Keep primary array and descriptor alive and immutable through use. Reject stale or mismatched views. | JMCS must identify the initialized session, supply the exact primary graph and define serialization, validity and invalidation. Do not derive identity from a dictionary. |
| Establish eligibility | Capability setter checks uint32_t supported and accepted masks, rejects unknown bits and acceptance outside support. | Require owner evidence of independent eligibility. Never infer acceptance from primary support. Negotiation belongs to 0.0.2.0. |
| Construct and register | CLReceiverDisplayGeometry separates physical mm, logical pixels and presentation rectangle (int32_t). info_augmentation checks eligibility before creation and validates the owned immutable result. Require distinct identity and valid bounds. Release rejected candidates. State owns a successful registration. | Need versioned field types, units, role, identity rules, features, timing, geometry source, validation and retain/release conventions. Keep production disabled. Independent construction is possible if authorized. |
| Publish | info_augmentation can build an owned candidate from borrowed stock under serialized lab ownership. Discard failure and select stock. | Require receiver selection and write ordering, error contract and ownership through consumption. Only JMCS output qualifies. |
| Withdraw and end | Generation-checked withdrawal detaches secondary state and permits deferred release. End the matching session before borrowed inputs expire. Never release the factory primary. | Need ordered revocation, in-flight completion and termination notifications. Prevent stale publication and release secondary resources once, including on shutdown. |

**Offline ownership.** `cl_lab_copy_validated_descriptor` borrows immutable fixture inputs, builds a private draft, requests an immutable copy from a trusted fixture adapter, releases the draft and validates the copy. Failure releases the copy. Success transfers one reference to the caller for release. No session view or capability is needed. The adapter must freeze nested objects too.

**Activation order.** The existing lab registration path requires an initialized owner, a current generation and accepted alternate-screen capability before constructing its own descriptor. This local eligibility input precedes registration and publication. It does not demonstrate actual iPhone negotiation. Offline results cannot be promoted through this API. Withdrawal detaches the registered object and defers release through outstanding borrows.

**Alternative owner contract.** An authorized owner could keep the live graph private, expose an immutable primary snapshot and accept a generation-bound registration request. This would require an owner-side check that the snapshot is still current, plus explicit write completion, revocation and disconnect rules. A copied plist alone cannot supply those guarantees.

The setup bridge uses a synthetic normalized input. Setup transport requires
separate authorization. ReceiverGeneration consumes generation and authority
inputs and AuthorizedMediaProvider handles generation-bound media units.
These downstream consumers cannot supply the initial handoff. Defer them.
No ordinary adapter defect was isolated.

Logical displays 0 and 1 each report 800×480. EDID prefers 1280×720 at
60 Hz. The development secondary uses 640×400. None selects production video
dimensions. For 0.0.1.17 require the applicable licensed protocol schema and
supplier mapping to the actual display configuration.

**Decision test for 0.0.1.18.** The existing input inventory and a filename
review of accessible USB research, manifests and ClarityLab identified no
matching integration kit. Availability from the supplier remains unknown.
Request a version applicability statement and supported SDK headers or
authorized source integration guide from Honda or Mitsubishi Electric.
Can a component borrow primary state after initialization and register,
publish and revoke a secondary under the same owner? Require ABI and calling
convention, thread and callback order, failure and release rules, permitted
use and a supported offline test target. If confirmed, bind only those
operations on API 17 ARMv7 Bionic. If the supplier rules out extension,
evaluate authorized source and build access before deciding on modernization.

For 0.0.1.19 compare actual receiver output before registration, with both
displays and after withdrawal. Require unchanged Type110 throughout, distinct
Type111 only in the middle and restoration of the original primary-only
response. Peer acceptance is separate. No factory run was performed.

## CivicAltScreen comparison

[Reviewed tree](https://github.com/carl0sra1n/CivicAltScreen/tree/4d1bb75508142f1fbaed76ca6445208072f3cb56) by carl0sra1n, repository created December 14, 2026 UTC. [Six commits](https://github.com/carl0sra1n/CivicAltScreen/commits/4d1bb75508142f1fbaed76ca6445208072f3cb56) cover release (82d0164), rename (cdf5477), main frame rate (cef75f1), metadata and recovery (fccef58), both rates (a4edef7) and left artwork layout (4d1bb75). The README credits ClarityLink 37c43aff as inspiration. No license identified. No source imported or deployment executed.

**Reported.** The author describes Apple and Google Maps on a 2016 Civic cluster alongside center CarPlay with iOS 27.0.1, page changes, reconnect and compass restoration. The tree contains implementation and build material. No committed demonstration, timing trace, capture or hardware test result independently establishes simultaneous output, warning priority, stability or passenger controls. The current generator defaults agree with the left artwork layout (x 196, width 388) while an older setup paragraph describes a different inset. Treat neither as Clarity calibration.

| Layer | Civic evidence | Clarity comparison | Classification |
| --- | --- | --- | --- |
| Hardware | MY16ADA Andromeda, Tegra 3 | MY16ADA HMCTRT, Tegra family | Comparative |
| ABI | ARMv7 | ARMv7 Android builds, private ABI unverified | Compatible at target level |
| Runtime | 4.2.2 API17 | 4.2.2 API17 | Identical declared level |
| Factory apps and receiver | Mitsubishi JMCS 1.F186.69 platform | 1.F1A2.45 platform, JMCS, shared receiver revision unknown | Different firmware |
| Graphics | Display 1 SurfaceView | Display-specific context and TextureView | Compatible API, different ownership |
| Decoder | Concurrent hardware decode reported | Two NVIDIA instances each produced 28/30 frames with CarPlay disconnected | Comparative |
| ExternalDisplay | Factory page integration | No authorized page and visibility contract | Unknown |
| Logical screens | Main 800×480, secondary content 584×192 | Both logical modes 800×480, EDID timing separate | Different coordinate layers |
| Physical aperture | Offset content with nested safe region | Visible bounds and scale unmeasured | Unknown |
| Warnings and camera | No Clarity evidence | Require priority and restoration evidence independently | Unknown |
| Native dependencies | Platform-specific additions | NDK and ordinary linkage tested, private compatibility unknown | Inferred subset only |
| Lifecycle | Page hiding and unplug restoration reported | Host invalidation and lab withdrawal tested | Comparative |

**Component decisions.** A means implemented locally, B partial, C needs qualification, D independent gap, E external prerequisite. No category implies vehicle acceptance.

| Gate | Responsibility and decision |
| --- | --- |
| .17 | A lab construction and validation. D map a safe region through scaling and clipping. E applicable field definitions, mapping, feature semantics and validator. |
| .18–.19 | E initialized owner, publication and revocation. B generation checks and local restoration. Firmware-specific interception supplies no transferable owner API. An authorized host can retain the primary and validate a generation-bound request itself. |
| .2 | E genuine iPhone negotiation. Keep both streams distinct. No inferred capability from UI. |
| .3–.4 | B staged setup, delivery confirmation and transport abstractions. E actual authorized peer and transport. |
| .5–.6 | E legitimate media source and security integration. A bounded AuthorizedMediaProvider and ReceiverGeneration handoff. C recovery at configuration and random-access boundaries. Avoid replay across generations. |
| .7 | C JNI, API17 buffer and surface codecs, independent window and cleanup. B visibility. Unknown page, warning or camera priority must withhold display. Keep Now Playing deferred and factory controls untouched. |
| Stability | C repeated withdrawal, loss of surface and fresh generation. Require concurrent primary continuity, bounded latency, memory and restoration on target. |

[Clusters](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) by alexpotv supports separating Android presentation from receiver internals. Alex offered attributed adaptation. No repository license identified, redistribution terms unresolved. [CarPlay-CRV](https://github.com/lylechencm-xh/CarPlay-CRV/tree/5258a3feaa950bdd12b0c7ae0804bcc05c769b78) and [DiPlay](https://github.com/shihabal3amri/DiPlay/tree/bf1238ee49dde1f23dd0b8ced1f46893107095f8) identify GPL-3.0 at repository level. CR-V queue capacity and keyframe retry pacing are useful comparisons. Inherited DiLink display logic supplies no Honda Type111 evidence. No third-party code incorporated.

**Decision.** Prioritize Civic for downstream Honda comparisons and retain Audi for responsibility separation. A fixed navigation window need not own the receiver. Neither a firmware update nor preexisting secondary constructor is logically necessary. No authorized integration boundary was established. Preserve Type110 and all factory functions. The existing owner-only visual check can constrain visible bounds only.
