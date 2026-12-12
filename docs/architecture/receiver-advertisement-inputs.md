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
