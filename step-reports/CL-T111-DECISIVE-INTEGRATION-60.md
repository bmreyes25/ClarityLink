# CL-T111-DECISIVE-INTEGRATION-60

## Decision

The preferred implementation is an authorized source-level JMCS extension, with the existing ClarityLink native companion called at three receiver-owned boundaries. This is technically designable; feasibility on this receiver depends on an authorized source or integrator build. The archived JMCS binary alone cannot supply those call sites. Treat the absence of a current plug-in API as a statement about the examined build, not a limit on a legitimately rebuilt receiver.

The smallest source integration keeps JMCS as the only owner of iPhone authentication, the Type110 primary screen, and the parent session. It makes a private Type111 child stream only after the phone's display offer is accepted by that session. The companion receives borrowed, generation-bound session inputs and returns owned candidates; it never authenticates, invents a primary identity, or reads receiver memory.

## Minimal JMCS-to-companion contract

The source or licensed receiver integrator would add these call sites without changing the stock Type110 path:

1. **Session and `/info`:** after the normal JMCS session and its primary screen exist, JMCS supplies the current session generation, the exact receiver-owned primary display array, the already accepted secondary-display capability state, and version-matched serialization callbacks. The existing `cl_info_copy_session_displays` helper returns an independent array candidate. JMCS alone decides whether and when that candidate is serialized. If the owner array, accepted state, or required descriptor fields are unavailable, JMCS sends its original response unchanged.
2. **Type111 SETUP:** the receiver's authenticated-session dispatcher recognizes a separately accepted type-111 request. It calls the stock SETUP path once and passes the normalized child request into the existing `cl_honda_setup_bridge_call` transaction. A source-level receiver adapter must provide the real request extraction, response construction, socket-write completion, and cleanup functions. A second child gets independent state and must not reuse JMCS's shared Type110 Start/Stop worker.
3. **Media and teardown:** only JMCS derives and uses the protocol security state. It hands the authorized Type111 codec configuration, owned access units, timestamps, and monotonically increasing parent/stream generations to the existing `AuthorizedMediaProvider` and `ReceiverGeneration` path. Child withdrawal retires Type111 only; parent-session teardown revokes the child and leaves stock cleanup in JMCS.

The companion already contains the project-owned pieces for these boundaries: generation-checked display ownership in `info_augmentation.c`, transactional SETUP/response lifecycle in `honda_setup_bridge.c` and `setup_dispatch.c`, independent bounded transport in `honda_setup_transport.c`, and generation-owned media delivery in the existing provider/decoder pipeline. Those functions are not connected to JMCS by the archived binary. The source-side adapter must use the actual licensed receiver headers and lifecycle; the normalized test callbacks are not an ABI to bind to an executable address.

## Model handoff checkpoint

Start from the existing components; do not create another receiver model:

- `src/claritylink-jmcs/native/info_augmentation.h` and `src/claritylink-jmcs/native/info_augmentation.c` — generation-bound primary-array borrowing and secondary candidate ownership.
- `src/claritylink-jmcs/native/honda_setup_bridge.h`, `src/claritylink-jmcs/native/honda_setup_bridge.c`, `src/claritylink-jmcs/native/setup_dispatch.h`, and `src/claritylink-jmcs/native/setup_dispatch.c` — one stock SETUP call, normalized child transaction, response commit/rollback, and teardown callbacks.
- `src/claritylink-jmcs/native/honda_setup_transport.h` and `src/claritylink-jmcs/native/honda_setup_transport.c` — bounded transport state keyed by parent and stream generations.
- `native/include/claritylink/authorized_media_provider.hpp` and `native/core/authorized_media_provider.cpp` — authorized provider admission, configuration/access-unit ownership, Type111 withdrawal, and Type110 isolation.
- `native/platform/android/jni_bridge.cpp`, `android/src/main/java/org/claritylink/android/Api17SurfaceH264DecoderFactory.java`, and `android/src/main/java/org/claritylink/android/IndependentDisplayWindowHost.java` — existing JNI, API17 decoder creation, and independent display host.
- `docs/research/cl-if-02a-receiver-contract-discovery.md` — static receiver findings; `docs/status/current.md` and `docs/status/blockers.md` — current evidence boundary and blockers.

Established negative results that should not be repeated: the ordinary sessionless JMCS `/info` response has 19 fields and no `displays` property, so it cannot answer initialized-session behavior; the reviewed binary exposes no supported companion callback or registration point; the examined SETUP path skips Type111. These describe the reviewed binary and path, not all possible receiver states or what authorized source changes can implement. Generic API17 shell `LD_PRELOAD` passed for project code but is only native loading, not JMCS integration. Binary interposition remains rejected. The early x86 AVD attempt failed because Intel VT-x was unavailable; the later ARMv7/API17 process run succeeded, so emulator setup is not the next dependency.

Exact external dependency: Honda/Mitsubishi or an authorized receiver supplier must provide version-matched JMCS source/build inputs or a licensed integration package, plus permission to add and bench-test source call sites for session-owned `/info`, accepted Type111 SETUP, authenticated media handoff, and child/parent teardown. The package must document the production descriptor geometry/identity and protocol response semantics. The required next evidence is a vendor-authorized test build and genuine iPhone bench session showing a receiver-generated secondary descriptor, accepted Type111 SETUP, original Type110 continuity, and independent child teardown. No additional factory-file collection or mock can supply this authority or prove acceptance.

The implementation must also include any protocol-required geometry and view-area fields, exact `altScreen`/feature response behavior, the actual Type111 SETUP shape, and stream protection rules from the authorized receiver SDK. The current laboratory `type=111` plus UUID candidate is an experiment profile and does not fill those production fields. Flipping the observed SETUP conditional alone would leave advertisement, independent stream ownership, keys, media, and teardown unimplemented.

## Evidence and experiments

**Question →** Can the project-owned companion initialize inside a real API 17 ARM Android process, and what does that establish about receiver integration?

**Method →** Built the existing synthetic CF callback harness as an ARMv7 API 17 shared object with NDK r23c's Android target, ARMv7-A, softfp and VFPv3-D16 flags. Ran the preserved Android 4.2.2 / `armeabi-v7a` image using the existing Emulator 30 ARM software-emulation path, a dedicated ADB server port, read-only AVD mode, and two fresh `/system/bin/sh` processes. No factory software, receiver process, vehicle, iPhone, authentication material, or protected data was involved.

**Observation →** The API 17 guest reported API 17 and `armeabi-v7a`; both fresh processes loaded the project library and emitted `CL_INFO_COMPANION_INIT_PASS`. The first direct-Clang build, without the project ARMv7 softfp/VFPv3-D16 target flags, produced `Illegal instruction`. Applying the target flags removed the failure. The exact faulting instruction in the first binary was not captured, so its cause remains unproven. The earlier x86 AVD attempt failed before guest boot because that emulator required Intel VT-x, which this Apple Silicon host does not provide.

**Conclusion →** A project-owned ARMv7 companion can load and execute its synthetic initialization checks in the local API 17 Android runtime. This goes beyond compilation and the prior QEMU linker check. It proves neither loading in JMCS nor access to receiver-owned session state, a supported receiver hook, authentication, Type111 acceptance, media, or Honda output.

**Next action →** Keep the project-side interface and transaction ready for a supplier-authorized source build. Do not repeat emulator setup or run another synthetic receiver simulation.

Existing target decoding evidence was reconciled rather than repeated: the Honda hardware probe produced 28/30 frames from each of two simultaneous NVIDIA H.264 decoders with CarPlay disconnected. This demonstrates basic dual-decoder capacity. Factory CarPlay decoder coexistence, decoder contention with the live Type110 stream, and the effect of a full-screen foreground app remain unverified. The probe's strict result was `INCOMPLETE`; it is not a Type111 receiver result.

## Separate requirements

| Requirement | State | What changes it |
|---|---|---|
| Filesystem and archived binary access | Verified for the reviewed Clarity baseline | New contradictory hash-matched production evidence |
| Companion ARMv7/API17 native compatibility | API 17 process load and synthetic init pass; no JMCS loading claim | Authorized receiver build invokes the companion in the real receiver process |
| Receiver integration | Not present in the reviewed JMCS build; source call sites are technically designable | Supplier/Honda development source, licensed receiver SDK, or vendor-built test image containing the call sites above |
| Legitimate protocol acceptance | Not tested by the companion process experiment | Authorized MFi/receiver implementation accepts a genuine iPhone Type111 exchange |
| Type110 preservation | Existing companion operations are designed to leave the primary entry and stock SETUP path untouched | Before/after test on the authorized source build with Type110 active and independent secondary failure |
| Factory Display 1 presentation and recovery | Android Display 1 exists; app frame admission and component-specific restoration are not proven | Supported display integration and version/part-matched recovery validation |

Native library loading, receiver integration, and protocol authorization are distinct gates. Successful `LD_PRELOAD` in an isolated Android shell cannot bridge them.

## Factory diagnostic exports

The archived diagnostic APK resources and December 11 menu observations identify `Save Connecting Phone Information` and `Save History of Application Information for iPhone`. No report output or manufacturer schema is in the evidence set. The labels suggest phone-connection and app-history summaries; they do not establish that either export contains initialized JMCS session display descriptors, accepted CarPlay features, or the serialized `/info` object. Do not activate a control solely to test this hypothesis. A service manual/data dictionary and a redacted, ordinary-UI export would be needed before an offline parser can be justified.

## Architecture choice

| Approach | Assessment |
|---|---|
| Authorized JMCS source or supplier development build plus the existing companion | **Preferred.** It can keep JMCS authentication and Type110 ownership while adding only the missing display/child-stream path. Requires supplier/Honda access to the build inputs and authorized protocol integration resources. |
| Separate dynamically loaded companion through a documented JMCS callback | Smallest runtime module if the integrator provides a supported callback. No such callback is established in this build. The Android process test validates only the companion's ABI/runtime compatibility. |
| Binary interposition into the installed receiver | Rejected for this project. It is not a supported integration contract and risks receiver/session state. Do not install or execute it on the Honda. |
| Independent licensed CarPlay receiver | Useful for a separate genuine Type111 development bench and downstream media tests. It owns a different receiver session and cannot by itself preserve this Honda's original center-display experience or reuse JMCS authentication. |
| External receiver hardware integrated by the head-unit supplier | Possible only if the supplier exposes a supported path to both preserve factory Type110 and route the licensed receiver's independent video to the Honda display stack. No such Clarity interface is established. |
| Replace JMCS with a full receiver | Does not meet the requirement to retain the existing Honda Type110 experience unless Honda/Mitsubishi co-integrate and validate the replacement. |

## External resources and questions

Apple's public materials describe route guidance in the instrument cluster and direct vehicle-system integrators to the MFi program for CarPlay integration. That is a legitimate development route, not public JMCS source or a guarantee that this firmware supports Type111. [CarPlay for vehicle systems](https://developer.apple.com/carplay/), [Apple MFi Program](https://developer.apple.com/programs/mfi/index.html).

The minimum useful supplier/Honda resource is a version- and part-matched authorized receiver development build or source integration package, its CarPlay receiver SDK/API contract, and permission to add/test the call sites above. It must specify accepted feature timing, display descriptor geometry/identity, Type111 SETUP request and response, session-bound security ownership, independent child lifecycle, and primary continuity. Separately request an authorized test image or bench setup and restoration procedure for part `39101TRWA720M1`, firmware `1.F1A2.45`. No additional filesystem artifact can create this source boundary or supply legitimate authorization.

Questions prepared, not sent:

1. For this exact part and firmware, can Honda/Mitsubishi provide a development build, source integration package, or licensed SDK for modifying the existing CarPlay receiver while retaining its authentication and Type110 behavior?
2. Where in the supported server-info and SETUP lifecycle may an integrator add a second display and child stream, and which exact descriptor fields, feature responses, session-owned objects, and teardown callbacks are required?
3. What authorized receiver-side operation binds the child stream to the existing authenticated iPhone session, selects its protection profile, and revokes it independently?
4. Can the receiver vendor build a test image that exposes these callbacks to a companion module while preserving the original Type110 path? What conformance test and rollback procedure applies to this exact receiver?
5. What are the documented output schema and privacy fields for the two ordinary iPhone diagnostic exports, and do they include the receiver-generated display list from an initialized session?

No party was contacted. The installed Honda receiver remains unchanged; `safeForHonda() == false`.

## Checkpoint verification and review

The exact public documentation/status diff received independent ECC review. No critical findings were reported; the reviewer requested explicit source paths and prior failed approaches in the handoff, now included above. Local `tools/check_repo_health.py`, `tools/check_public_safety.py --all`, `tools/check_source_discovery.py`, and `git diff --check` passed. The focused integrity pytest could not start because the selected host Python has no `pytest` module; no code changed in this documentation checkpoint. The API17 ARMv7 process experiment is recorded above as the applicable runtime result; hosted API17 runner startup remains a separate suspected infrastructure issue.

## Milestone and next experiment

**0.0.1.x remains incomplete.** Its original acceptance gate requires the real initialized JMCS session to generate the receiver-owned secondary display information while preserving the primary descriptor. The new API17 run validates only project-owned process initialization. It supplies no receiver-generated advertisement or genuine iPhone acceptance.

The smallest decisive next experiment is a supplier-authorized JMCS development image on an isolated bench with one genuine iPhone session: capture the receiver-generated `/info` object and SETUP callback results before and after the source-level adapter, with Type110 active. Require unchanged primary identity/fields, exactly one version-matched Type111 descriptor after the accepted feature state, Type110 continuity when the child is withdrawn, and receiver-owned teardown. No vehicle test is proposed until this source build passes, recovery is independently reviewed, and a separate owner-approved scope exists.
