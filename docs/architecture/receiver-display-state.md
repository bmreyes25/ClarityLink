# Receiver owned display state and advertisement boundary

## Advertisement input specification

Campaign 65 input provenance, requirements, and the current production blocker are
maintained in the single [receiver advertisement input specification](receiver-advertisement-inputs.md).
This document describes the project-owned state and lifecycle implementation.

## Implemented project boundary

`src/claritylink-jmcs/native/receiver_display_state.{h,c}` owns one in-memory
session state machine. It keeps the factory primary display array and primary
descriptor as borrowed references, and only owns a secondary descriptor after
successful registration. Internal roles identify the factory primary and the
independent Navigation display separately. Capability support and acceptance
are separate bitmasks. Geometry stores physical size, logical resolution, and
the presentation rectangle as distinct quantities. Registration is rejected when
the generation is stale, Type111 capability is unsupported or unaccepted, the
descriptor aliases a primary entry, or any geometry field is missing or out of
bounds. Capability revocation immediately makes the state ineligible for
advertisement; the lifecycle owner then withdraws the retained descriptor.
Withdrawal releases it and returns to a primary-only state, deferring that
release until a synchronous retaining append returns when withdrawal is
reentrant. Session termination detaches and clears borrowed session pointers
before releasing owned references, so a release callback cannot overwrite a
replacement session.

`cl_info_copy_session_displays_with_owner_context()` is the sole
advertisement-copy owner. The Campaign 63
`cl_info_copy_session_displays_with_owner_descriptor()` symbol keeps its
original C signature for binary callers and returns a fail-closed error because
it has no safe explicit state context. New source callers use the context-aware
symbol. Its owner-factory policy is separate from the
synthetic `type=111` plus UUID policy. It checks exact session generation and
primary-array identity before construction, eligibility before factory call,
descriptor validation after construction, and freshness after validation and
array creation. It preserves each original primary descriptor by reference and
returns the owner-produced descriptor unchanged. The callback must transfer
one owned immutable reference on success; it is released on every failure.
The caller must serialize this operation against withdrawal and response
consumption. Physical, logical, and presentation geometry is configured once
per generation before registration; later configuration changes require a new
generation. The validator must check the complete descriptor against that
authoritative geometry, role, distinct identity, and session. The owner context
places `CLDisplayProfile` first and links the same lifecycle state through an
explicit owner-context argument. The API verifies that the session profile is
exactly the context's embedded profile before it reads the state pointer; a
standalone profile cannot trigger a container cast or out-of-bounds read. The
original `CLInfoSessionView` and `CLDisplayProfile` ABI layouts remain unchanged.

## Protocol-informed lab descriptor

The `CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR` path is a separately
authored experiment, not a Honda adapter. It derives physical width/height,
logical width/height, and a single `viewAreas` entry from the validated
`CLReceiverDisplayGeometry`: the ViewArea covers the logical frame and its
nested `safeArea` is exactly the configured presentation rectangle. The
`initialViewArea` index is zero. Array and dictionary callback tables must be
verified retaining callbacks; construction reads each inserted value back,
and the validator checks every geometry value and nested object before the
existing augmentation path publishes it beside the unchanged primary.

This structure follows the pinned Audi/Škoda comparative secondary-display
shape and the project's existing host model. It demonstrates that Honda need
not have preimplemented Type111 descriptor construction for ClarityLink to
author a protocol-informed candidate. It does **not** establish the precise
Honda receiver schema, accepted-feature source, legitimate JMCS owner callback,
serialization point, or supported withdrawal hook. Do not enable this lab
policy in a production adapter.

This is a project-owned development contract, not an OEM SDK adapter. The
owner-factory still needs the authorized supplier's descriptor constructor and
validator. Neither the repository's synthetic profile nor a passing host test
establishes JMCS invocation, accepted Honda capability, or a production wire
schema. With no authoritative production keys/values, production construction
must remain disabled.

## Compatibility evidence matrix

| Requirement or observation | Evidence class | What the evidence establishes | Still unavailable |
|---|---|---|---|
| Build `1.F1A2.45`, target JMCS archive, and ARMv7/API17 identity | Directly established for preserved artifacts | Static target/build identity and platform ABI | A matching authorized source build or vendor API |
| Android 4.2.2 / API 17 and Tegra platform | Directly established for preserved platform evidence | OS/API and NVIDIA Tegra family context | Production receiver behavior of this implementation |
| HMCTRT receiver model | Directly recorded in existing target evidence | Model label associated with the preserved receiver | Supplier support or adapter ABI |
| Display 0 800×480 and Display 1 800×480 | Direct observations in existing diagnostics | Two Android logical display modes | Negotiated Type111 geometry or cluster-native viewport |
| `Clarity Normal.edid` preferred timing 1280×720 at 60 Hz | Direct EDID observation | Preferred timing advertised by that EDID | Active Android mode or Type111 geometry |
| Factory measurement 174×104 mm | Reported measurement | A measured physical display size was reported | Exact display surface to which it maps |
| Historical 153×92 mm | Direct local configuration value | A `System/Display` configuration value | Whether it is serialized or maps to Type111 |
| Honda descriptor builder selects one main screen | Direct static evidence | The reviewed builder's one-screen construction path | A supported multi-display source/API |
| CarPlayService and registered Mitsubishi libraries | Direct artifact inventory; some behavior documented externally | Components and library registrations exist in the preserved system | Public receiver extension contract or display-admission API |
| Mitsubishi ExternalDisplay framework owns Android display windows | Direct static evidence for reviewed artifacts | Factory app composition ownership and lifecycle | A supported arbitrary-frame or `Surface` ingress |
| Android supports independent logical displays and Presentation | Externally documented Android API behavior | Platform-level composition primitives | Honda permission, admission, warning order, or restoration |
| Descriptor fields, negotiated Type111 geometry, and Navigation region | Unavailable | No project code may infer these values | Version-matched supplier schema and accepted-session input |

The geometry values above are intentionally not interchangeable. In
particular, neither 800×480 display mode, the 1280×720 EDID preferred timing,
174×104 mm reported measurement, nor historical 153×92 mm configuration
establishes negotiated Type111 video geometry or a physical Navigation
aperture. See [Honda descriptor evidence](../../research/carplay/honda-display-descriptor.md)
and [Navigation safe-area evidence](../../research/navigation-safe-area.md).

## Evidence level

- **Compile compatibility:** the project-owned C code is compiled for host and
  ARMv7 Android API 17 targets.
- **Laboratory runtime:** the existing CoreFoundation-compatible host harness
  exercises ownership and lifecycle semantics; this is not Honda CFLite.
- **Authorized receiver integration:** not established. No version-matched
  authorized source/API package is available in this checkout.
- **Honda production compatibility:** not established. No genuine
  receiver-generated advertisement or iPhone acceptance evidence exists.

`safeForHonda() == false`; no vehicle or installed receiver was operated or
changed.
