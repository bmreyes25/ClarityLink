# Type111 receiver negotiation contract (evidence-bounded)

**Question →** Which receiver advertisements and accepted features preceded a genuine phone Type111 SETUP, and what can ClarityLink model without assigning Honda compatibility?

**Method →** Re-read the sanitized Step 43P event trace and metadata; compare the Honda CL-61/62 and earlier SETUP/display analyses; inspect existing capability and native bridge source; check pinned OCBM, carlink_linux, xcertplay, and MHI2 records. No receiver, vehicle, or phone was contacted.

## What the evidence establishes

| Item | Finding | Evidence class |
|---|---|---|
| Session feature proposal/response | Step 43P proposed `altScreen`, `viewAreas`, and other tokens; the PlayPort run returned `enabled_features=iAPChannel,viewAreas,altScreen`. The actual retained record is an allowlisted event summary, not a raw plist. | `CURRENT_IOS_LAB_CONFIRMED` (one PlayPort profile) |
| Display advertisement | The following `/info` event had two display entries, types 110 and 111, each with a display UUID, `viewAreas`, and `initialViewArea`; the Type111 entry also had an `initialURL`. Geometry and URL values are synthetic profile values, and causal necessity of individual fields was not isolated. | `CURRENT_IOS_LAB_CONFIRMED` for presence/order; `SYNTHETIC_TEST_VALUE` for configured values |
| Type111 SETUP | Type111 SETUP was observed before Type110. The request carried a `streamConnectionID`, different from Type110; a distinct port was returned and its socket connected. Both streams delivered video. | `CURRENT_IOS_LAB_CONFIRMED` for this session |
| SETUP response shape | The redacted PlayPort event records response keys `type,dataPort`; it does not preserve a raw response. Existing ClarityLink native bridge contracts preserve stock response and stage a private Type111 candidate, but have no verified Honda binding. | `CURRENT_IOS_LAB_CONFIRMED` summary; `SYNTHETIC_TEST_VALUE` for ClarityLink bridge |
| Type111-specific feature minimum | The 43P profile accepted both `altScreen` and `viewAreas`; it did not vary either independently. It cannot show whether both, either, or additional display structures caused the request. | `UNKNOWN` |
| Event and presentation state | OCBM reports a runtime sequence with Type111 SETUP followed by screen resource focus; it distinguishes requesting a stream from presenting cluster UI. `requestUI` is described as a content step, not the encoder gate. This is OCBM's receiver/version, not Honda or 43P. | `EXTERNAL_RUNTIME_REPORTED` |
| Feature dependency and response stage | carlink_linux documents `/info` bitfields/descriptors separately from a SETUP-response `enabledFeatures` list. Its iOS 27 analysis says `altScreen` requires a second display and `viewAreas` requires matching area structures. These are source analysis/commentary, not a Honda runtime observation or a universal rule. | `EXTERNAL_SOURCE_CONFIRMED` |
| Different receiver profiles | xcertplay source conditionally includes its alternate display based on accepted `altScreen`, and gates UI-context URL keys on `uiContext`; OCBM's receiver source separately implements Type111, while its checked-in 2026-07-12 record reports a live Type111-before-110 exchange after advertising/accepting `altScreen`. | `EXTERNAL_SOURCE_CONFIRMED`; runtime claim `EXTERNAL_RUNTIME_REPORTED` |
| Display versus stream identity | 43P logs distinct Type110/111 connection IDs. Honda's recovered `uuid` comes from the main Screen profile; CL-61 observed a CFString only on the initialized default profile. Honda's traced Type110 SETUP uses `streamConnectionID`; no UUID-to-stream link was found. | `CURRENT_IOS_LAB_CONFIRMED`; `HONDA_STATIC_CONFIRMED` (bounded path); `HONDA_RUNTIME_OBSERVED` (default profile only) |
| Honda `/info` | Reviewed `jmcs` constructs one main-display dictionary from `ScreenCopyMain()` and serializes it under `displays`. No secondary descriptor or `extendedFeatures` construction is established in that path. `uuid` is copied and inserted as an object; default-profile type is CFString, production profile remains unknown. | `HONDA_STATIC_CONFIRMED`; bounded `HONDA_RUNTIME_OBSERVED` |
| Honda feature response | The reviewed SETUP path does not establish an accepted `enabledFeatures` set or response owner. Existing stock Type110 behavior remains the only confirmed dispatch. | `HONDA_STATIC_CONFIRMED` (reviewed artifact/path); feature semantics `UNKNOWN` |

## Direct answers to the negotiation questions

1. **Advertisement before Type111:** the captured phone profile had accepted `altScreen` and `viewAreas`, followed by `/info` with a second type-111 descriptor. The capture does not show which field caused Type111. (`CURRENT_IOS_LAB_CONFIRMED`; synthetic configured descriptor values.)
2. **Message stages:** accepted feature tokens are in the session SETUP response (`enabledFeatures` per retained 43P summary); display descriptors are in `/info`; stream identity and transport port are in per-stream SETUP. (`CURRENT_IOS_LAB_CONFIRMED` for this profile.)
3. **Feature set:** `altScreen` is accepted in 43P; `viewAreas` is accepted there too. OCBM reports auto-SETUP after `altScreen`; xcertplay has its own `altScreen`/`uiContext` conditions. No universal combination is established. (`EXTERNAL_RUNTIME_REPORTED`, `EXTERNAL_SOURCE_CONFIRMED`; other combinations `HYPOTHESIS`/`UNKNOWN`.)
4. **Identity:** display UUIDs distinguish descriptors in the recorded profile; Type110/111 `streamConnectionID` values are separately present and distinct. A UUID-to-stream correlation rule is `UNKNOWN` for Honda.
5. **Admission state:** evidence supports negotiated `altScreen`, a secondary descriptor, a valid Type111 stream request, independent connection identity, a live authenticated parent, and transport readiness as the conservative model prerequisites. Honda's accepted-feature owner and Type111 transport/authentication operations are `UNKNOWN`/not established.
6. **Events and presentation:** OCBM reports a screen focus event after Type111 SETUP; requestUI/cluster URL controls content presentation, not initial stream request. `EXTERNAL_RUNTIME_REPORTED`, not Honda-confirmed.
7. **Stream versus navigation content:** separate. A Type111 stream can be negotiated before Maps content is presented; OCBM reports that requesting navigation UI affects content. Honda trigger semantics remain `UNKNOWN`.

## Receiver-side candidate sequence

1. In session SETUP, retain the stock accepted `enabledFeatures`; add only requested features for which the implementation has matching structures and behavior.
2. Make accepted `altScreen` contingent on a separately identified secondary display descriptor. Keep candidate display UUID distinct from the primary UUID; do not assume Honda's UUID semantics from its Type110 path.
3. Return `/info` with the unchanged Type110 descriptor and the candidate Type111 descriptor only after the synthetic feature state accepts `altScreen`.
4. Admit one Type111 stream only when that state is active, the request has a distinct nonzero stream connection ID, the authenticated parent is current, and a separately owned transport is ready. Keep Type110 on its stock path and retain its fallback response through serialization/delivery.
5. OCBM's current documentation reports that the advertised/accepted alternate capability elicited automatic Type111 SETUP; later focus/UI operations affected presentation/content. This explains why media SETUP and visible navigation content are separate stages. It is external evidence, not a Honda requirement.

The 43P list is a **profile observation**, not a universal minimum. xcertplay's `altScreen`/`uiContext` conditions and OCBM's `altScreen` path differ in implementation. Do not combine them into one mandatory token set. `uiContext`, `cornerMasks`, `focusTransfer`, URLs, view-area values, modes, per-display HID, and resource/focus behavior remain conditional, external, or unknown for Honda. An advertised feature without its corresponding data/operation is not supported; carlink_linux explicitly characterizes this as an iOS-27 implementation rule, not a Honda or universal protocol guarantee.

## Source provenance

- Step 43P sanitized capture: `research/lab/captures/43p/{session-summary.json,oracle-events.redacted.jsonl,session-metadata.md}`; PlayPort source revision `f2679a26a593f544ba7822dfbac870544b4af92a`; phone/iOS build unknown.
- Honda default display UUID receipt: private CL-61 offline execution evidence was reviewed; no UUID values or private captures are copied into this change. CL-62 confirms the callback limitation without reproducing proprietary offsets or ABI details.
- OCBM `docs/carplay/06_AV_PIPELINE.md`, revision `94e4a438f550af94f42ffab8345308f8365471a0`: external source analysis and author-reported live runtime evidence; reports Type111 auto-SETUP after `altScreen` advertisement/acceptance and separate screen focus/presentation.
- carlink_linux `docs/CARPLAY_CAPABILITIES.md`, revision `fbbfa59400dac4704f34a5d76e745080ce7d6338`: source-author analysis of iOS 27 SETUP-response feature tokens and structure obligations; not an observed Honda contract.
- xcertplay `AirPlayInfoPlist.kt` and associated setup flow, revision `1298fb35e29ee30e7bd849cb0e751b52aa22a13f`: source construction, not independent Honda compatibility evidence. Its example UUIDs and capability combination are not universal constants.
- MHI2 comparison: Step 47 pins `f4d4da979627c00c3ed617ac67853adb7f428839`, `6ff7ca40107fb27126fef7fb0c5023252d610871`, `21f501611b0b28dbdeb2849e8443ce90ec9517ff`, and `652448ddc1d5c9dd2f4a673b9950cf3c6a9195a4`. These establish distinct platform implementations, not Honda ABI compatibility.

## Engineering conclusion

The model now has an explicit synthetic control-SETUP feature acceptance step connected to the existing `/info` builder. It preserves pre-existing accepted values, intersects new acceptance with both the phone proposal and an explicit implemented-feature profile, and suppresses Type111 advertisement unless `altScreen` is accepted. This is a model acceptance boundary, not a native Honda `enabledFeatures` constructor and not genuine negotiation. Existing C `info_augmentation` still creates only `{type:111, uuid:<synthetic string>}`; the native bridge still has no receiver-owned feature-state binding.

**Honda gap →** Honda's reviewed receiver has an internal one-display capability producer and stock Type110 dispatch. The evidence does not establish a supported extension API, accepted-feature construction/ownership, Type111 SETUP dispatch/security/transport, or a mechanism for an authorized component to participate in Honda's existing session. Internal call sites are not an extension interface. CL-62 also establishes that the recovered display callback requires a real Honda session with its initialized Screen association; the archived offline guest does not initialize one, so that callback cannot be dynamically exercised there without fabricating state.

`safeForHonda() == false`; `HONDA_TYPE111_NOT_PROVEN`; `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED`.
