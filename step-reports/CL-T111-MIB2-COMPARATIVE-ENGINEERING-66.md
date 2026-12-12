# CL-T111-MIB2-COMPARATIVE-ENGINEERING-66 — factory receiver comparison

**Question →** Which receiver-side responsibilities in Audi's working
secondary-display implementation can ClarityLink implement on Android API 17,
and which require Honda-specific development authority?

**Method →** Pin and inspect the published receiver seams, lifecycle and build
records in the comparative projects; compare those responsibilities against
the preserved Honda JMCS and ClarityLink implementation evidence. Implement and
test one project-owned producer path using the existing native display state
and advertisement copy path. No comparative source or Honda private material
was copied into this report or implementation.

## Pinned references and evidence classes

| Reference | Reviewed revision | License/status | What the reviewed source establishes |
|---|---|---|---|
| [mib2q-carplay](https://github.com/kamgurgul/mib2q-carplay/tree/07bc417cf03c9cb49d79334cef9e440ecb9c85f2) | `07bc417cf03c9cb49d79334cef9e440ecb9c85f2` | GPL-3.0 | Published implementation and compatibility matrix for Audi MHI2Q; developer reports a tested A5/MU1329 and community reports on listed firmware/vehicles. The README separates tests, host checks and vehicle reports. |
| [mhi2_altscreen_carplay](https://github.com/harman-f/mhi2_altscreen_carplay/tree/4b76f1626abacc45af2c8edeaeb4187b39d62c6b) | `4b76f1626abacc45af2c8edeaeb4187b39d62c6b` | GPL-3.0 | Published experimental ScreenAlt receiver, control and display integration. Its status records a developer-reported moving Stream-111 result on a Škoda MU1440 with Apple Maps, Google Maps and Waze; later lifecycle and safe-area requirements remain open. |
| [mib2q-carplay-rgi](https://github.com/luka-dev/mib2q-carplay-rgi/tree/a76f46935a3047b9b3c1928cd58731a80218fbf7) | `a76f46935a3047b9b3c1928cd58731a80218fbf7` | GPL-3.0 | Source-level detail for the stock DIO seams and independent AltScreen receiver. The project documents a vehicle-tested MU1440 path and version-specific recovery/compatibility limits. |
| [Clusters](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) | `2b9844e4c174df281de99e8e084ae7ee52ad1f61` | No license declared at this revision | Developer describes a Civic Android 4.2.2 external-display app. It demonstrates an Android display/window host, not CarPlay Type111 receiver behavior. Existing ClarityLink records a separate owner permission for prior host adaptation; this campaign imports no source. |

Code and documentation were reviewed at these pins only. Repository claims are
attributed as developer reports unless separately verified in the referenced
source. Community vehicle reports are not independent compatibility
certification. No GPL source was copied. `Clusters` material was not copied.

## Receiver responsibility matrix

| Responsibility | Audi factory receiver and extension | ClarityLink now | Transferable work and target-specific boundary |
|---|---|---|---|
| Session and primary Type110 | Stock `dio_manager`/`libairplay` retains the existing CarPlay owner and main stream. The extension loads in the DIO process and subscribes once to the stock `/info`, SETUP and teardown seams; it does not create a second CarPlay login. Stock code handles the existing 110 path. | The borrowed primary display array, owner session view, generation fence, accepted-capability gate and unchanged-primary copy path already exist. No authorized JMCS call site supplies the live receiver objects. | **General:** one authority owns session, authentication and primary state. **Audi-only:** DIO process, exact QNX PLT seams and HMI ABI. **Honda gap:** supported initialized-JMCS integration inputs and call site. |
| Secondary display and advertisement | The extension preflights that its 111 endpoint can be fulfilled, then adds its own cluster identity/descriptor and features to the stock-produced `/info` response. It separately adds `enabledFeatures` in control SETUP. A partial advertisement is withheld because the phone builds session configuration from the advert. | The owner factory boundary and state validation existed; Campaign 66 adds a direct lab-only descriptor creator inside `receiver_display_state`, called through the existing owner-context advertisement path. It preserves primary references, requires same-generation accepted `altScreen`, logical bounds and a distinct Type111 identity. | **General:** create, validate and publish a second descriptor transactionally before advertising it. **Comparative lab schema only:** `type`, `uuid`, `widthPixels`, `heightPixels`; these are not asserted as Honda production fields. **Honda gap:** descriptor schema, display role encoding, accepted state source and publication call point. |
| Secondary-stream lifecycle | The independent AltScreen receiver handles only its 111 SETUP, listener/port, stream input and per-stream teardown; the project documents isolation from stock Type110 and restoration of stock navigation context. | `HondaSetupBridge`, transport/provider lifecycle, generation checks and receiver display withdrawal are project-owned. None is wired to a real JMCS stream or advertisement callback. | **General:** independent generation, resource ownership, rollback and withdrawal. **Audi-only:** port rules, DIO callbacks, QNX process and transport details. Honda stream/security values are not inferred. |
| Decode and factory display composition | Audi's independently received compressed video is passed to its platform renderer/composition path; the reviewed Audi sources use QNX Screen/MOST and firmware-specific cluster contexts. | ClarityLink already has synthetic provider → MediaCodec → TextureView/display-host coverage. Honda's Mitsubishi ExternalDisplay framework renders structured factory Navigation, but its existence does not prove an arbitrary Type111 decode/composition handoff. | This is substantially downstream of the receiver-advertisement gap and is not rebuilt here. Transfer only the separation of receiver producer from platform compositor; QNX Screen/MOST, Android DisplayManager and Honda ExternalDisplay are different APIs and ownership contracts. |
| Platform display framework | Audi's extension uses firmware-specific DisplayManager contexts, QNX Screen/MOST paths and the existing cluster composition pipeline. | ClarityLink already has a separate Android API 17 window host and reuses its existing decoder/renderer. Honda research identifies Mitsubishi ExternalDisplay and Android displays but does not establish a Type111 window/admission contract. | **General:** keep receiver advertisement and platform presentation as separate owners. **Target-specific:** QNX Screen/DisplayManager/MOST versus Android WindowManager/Mitsubishi framework. Do not port Audi addresses or treat the Civic host as a Clarity receiver API. |
| Failure isolation, withdrawal and recovery | Published code preflights advertised functionality, handles Type111-specific teardown without killing the whole DIO session, and documents stock-map recovery. Version guards and recovery packages are part of the implementation, not implied by a successful map frame. | ClarityLink models fail-closed registration, immutable owned descriptor lifetime, stale-generation rejection, capability revocation, primary preservation and withdrawal. These are tested against project-owned callbacks, not JMCS. | **General:** preserve the primary path when the optional path fails; withdraw advertisement and restore primary-only state. **Target-specific:** Audi's process monitor, recovery card and warning/context behavior. Honda warning priority and independent restoration remain unverified. |
| Build, diagnostics and regression | The comparative projects document QNX 6.5 ARMv7 cross-builds, firmware-specific source/profile checks, host tests and dated vehicle evidence. Their reported car results are tied to exact Audi/Škoda profiles. | Existing ClarityLink tooling targets Android ARMv7 API17 with NDK r23c; host CoreFoundation ASan/UBSan tests and a freestanding ARMv7/Thumb Unicorn harness execute the same C sources. Hosted API17 x86 runtime covers other Android components, not this Honda receiver path. | **General:** pin the target profile, preserve testable seams, distinguish host/build/target/vehicle evidence, and test negative lifecycle controls. **Target-specific:** QNX ARMv7 ELF/runtime is not Bionic API17 ABI. Similar CPU family does not imply compatible ABI, loader or receiver internals. |

The source locations behind the receiver comparison are the RGI
[AltScreen handshake and receiver path](https://github.com/luka-dev/mib2q-carplay-rgi/blob/a76f46935a3047b9b3c1928cd58731a80218fbf7/docs/altscreen-and-video/ALTSCREEN_CLUSTER_VIDEO.md),
[DIO seam/ownership architecture](https://github.com/luka-dev/mib2q-carplay-rgi/blob/a76f46935a3047b9b3c1928cd58731a80218fbf7/docs/reference/ARCHITECTURE.md),
and the original project's
[module boundaries](https://github.com/harman-f/mhi2_altscreen_carplay/blob/4b76f1626abacc45af2c8edeaeb4187b39d62c6b/docs/architecture/MODULE_BOUNDARIES_AND_PORTABILITY.md)
and [runtime contract](https://github.com/harman-f/mhi2_altscreen_carplay/blob/4b76f1626abacc45af2c8edeaeb4187b39d62c6b/docs/architecture/RUNTIME_CONTRACT.md).

## Honda constraints and architecture decision

The preserved Honda evidence says the reviewed JMCS `/info` path selects one
factory primary Screen and emits one descriptor; the reviewed SETUP path
handles Type110 and omits Type111. The singleton producer and its known field
limits are recorded in the [Honda display-info trace](../research/carplay/honda-copy-displays-info.md)
and [primary descriptor evidence](../research/carplay/honda-display-descriptor.md).
The stock receiver's absence of a second-display producer in this build is an
implementation gap, not proof that a project-owned authorized receiver build
cannot add one.

Honda has two Android logical displays observed at 800×480. The recovered EDID
prefers 1280×720 at 60 Hz. Reported physical measurement is 174×104 mm; the
historical local configuration is 153×92 mm. These remain separate facts and
none supplies negotiated Type111 geometry or the Navigation safe area. The
Mitsubishi ExternalDisplay framework renders factory Navigation on logical
Display 1, but that does not establish a Type111 descriptor or receiver media
handoff. ClarityLink therefore keeps physical measurements, logical geometry,
and negotiated geometry distinct.

The comparative design does not justify another owner, lifecycle manager,
simulator, transport, or renderer. The project-owned gap that can be closed
without Honda protocol claims is concrete descriptor creation and validation
inside the existing `receiver_display_state` owner, followed by the existing
`info_augmentation` copy path. That implementation is explicitly selected by
`CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR`; production construction remains
disabled behind the existing owner-factory policy until Honda supplies its
authorized contract.

## Experiment and observed result

**Question →** Can the current receiver-owned display lifecycle build a
distinct secondary object and publish it after the unchanged primary without
adding another factory callback?

**Hypothesis →** A bounded lab profile can reuse the owner state, accepted
capability gate, geometry validation, existing CF API, copy/preserve operation
and withdrawal path. Its behavior can be executed on the API17 ARM target
without asserting Honda field semantics.

**Method →** Add a four-field lab-only descriptor builder and revalidation to
`receiver_display_state.c`; allow the existing `info_augmentation` entry point
to select it only under the explicit lab policy with NULL factory callbacks.
Add positive and negative controls to the existing host and ARM harnesses.

**Observation →** The focused suite passes **6 tests** with
`CL_NATIVE_REQUIRE_TARGET=1`: host CoreFoundation with ASan/UBSan, API17 ARMv7
object/ELF checks, the freestanding ARMv7/Thumb Unicorn execution, and the
existing display-state regressions. Controls verify invalid geometry rejection,
primary Type111 collision rejection, unsupported accepted capability, one
secondary object on repeated copy, unchanged primary reference, and withdrawal
with balanced descriptor ownership. The existing API17 shared-object proof
target also builds the display and advertisement functions and checks their
export/import/ELF contract (**2 tests passed**).

**Conclusion →** ClarityLink can now build, validate, copy and withdraw an
independent comparative lab descriptor inside its existing receiver state and
native companion. This is newly implemented project-owned upstream behavior.
The ARM harness executes the project code with synthetic CF callbacks; it is
not an Android Bionic run, original JMCS call, Honda-generated `/info` response,
iPhone acceptance or physical cluster result. The descriptor fields, UUID
selection, accepted state and geometry in this experiment are lab inputs.
Production-oriented checkpoint **0.0.1.17 is still open**; the published
0.0.1.16 specification remains the latest accepted numerical checkpoint.

**Next experiment →** Integrate a legitimately supported initialized-receiver
adapter only when its documented API exposes the exact borrowed primary
objects, same-session accepted capability state, and lifecycle callbacks. Until
then, the next useful offline step is a source-level contract test of the
project-native export surface against the existing fixture, while keeping
production policy disabled. No additional Honda firmware collection would
answer that integration question.

**Safety →** `safeForHonda() == false`. No vehicle, installed receiver,
connected iPhone, credentials or protected Honda artifacts were used or
modified. No third-party implementation source was copied.
