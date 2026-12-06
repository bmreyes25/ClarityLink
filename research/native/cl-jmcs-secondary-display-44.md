# CL-JMCS-SECONDARY-DISPLAY-44 — capability, renderer, and recovery closure

## Scope and method

**Question →** Which secondary-display work can be implemented safely against the recovered Honda receiver and Mitsubishi display host, and what separate display/recovery evidence is still missing?

**Method →** Review the Campaign 43 callback result; the MY16ADA receiver multi-display audit; the preserved Honda display service, Binder, manifest, and WindowManager analysis; HondaHack's recovered output path; existing `SecondaryDisplayHost` and capability types; the preserved live system and root-startup snapshots; historical recovery findings; Apple R15 material; and current Honda/Mitsubishi public service information. No private receiver callback, vehicle, live phone, or restoration action was invoked.

**Observation →** Campaign 43 passes a real JMCS-created display dictionary to an independently authored test DSO, but its 960×540/60 profile has zero physical dimensions. Static JMCS evidence still has one configured primary screen and one singleton Honda proxy callback set. Honda's external-display process owns the Android Display 1 root windows. Its reviewed Binder surface is control/status-oriented and does not accept arbitrary decoded frames or a `Surface`. HondaHack inserts a regular Android View from inside that process through Xposed; the separate 584×191 bitmap rectangle is local to a HondaHack layout. Saved Display 1 captures show 800×480 full-frame layers but do not show the full physical cluster. No authoritative navigation aperture or third-party display grant is established.

**Conclusion →** No production capability serialization, receiver callback binding, or display Surface adapter can be added without guessing the missing Honda-owned contracts. Existing ClarityLink capability/configuration and `SecondaryDisplayHost` code remains synthetic or candidate-only and fail-closed. A meaningful code change would require a real receiver stream grant or Honda host Surface-admission interface; inventing either would not advance an authorized integration.

**Next action →** Obtain (1) an authorized receiver contract for session-bound Type111 stream identity, configuration, delivery, ownership, revocation, and Type110 isolation, and (2) an authorized renderer contract for caller admission, Navigation viewport, Surface lifecycle, warning preemption, revocation, and factory restoration. These may be answered by an OEM-authored interface/sample or explicit service documentation. Existing evidence does not justify another physical experiment or a receiver/display patch.

## Evidence matrix

| Requirement | Evidence and classification | ClarityLink disposition | Confidence / unknown |
|---|---|---|---|
| Display identity and role | Apple states that R15 adds second-screen support and multiple H.264 streams, with display/view-area configuration. Honda `jmcs`'s examined display-info path selects its main screen; Campaign 43's real object has one receiver-created profile. | Keep primary Type110 owned by JMCS. Type111 stays disabled in production. | High for examined Honda build/path; no authorized second-display descriptor is present in evidence. |
| Pixel and physical dimensions | Campaign 43 receiver object: 960×540 at 60 FPS, physical dimensions zero. Existing private config also records 800×480 Display 1 logical output and a distinct 153×92 mm primary/center mode. | Never use either value as the cluster navigation output profile. Existing synthetic geometry remains test-only. | High that Campaign 43 values are unvalidated; physical Type111 display configuration unknown. |
| View/safe areas | Apple describes view areas and a safe area contained within them. `research/navigation-safe-area.md` distinguishes 800×480 logical pixels from HondaHack's `(0,24,584,191)` local layout; the mapping to cluster coordinates is absent. | No production profile or safe-area serializer. | High for separate coordinate spaces; actual physical navigation viewport/transform unknown. |
| Frame rate and codec configuration | Receiver's display-info dictionary reports a default 60 FPS; the preserved JMCS `j_config.xml` configures the existing center stream separately. No actual Type111 format negotiation exists in JMCS. | Do not bind provider format to the default display-info dictionary. A future authoritative stream-specific VideoConfig must own resolution, codec parameters, and timing. | High for examined files; no Type111 negotiated config or callback. |
| Session/stream ownership and media | The singleton `libcarplay_proxy` callback contract and current one-screen setup do not define independent Type111 ownership. Campaign 43's callback is test-only and synchronous; it borrows a dictionary, not media authority. | No production provider registration from the display-info callback. Production authorization remains fail-closed. | High for the reviewed code; external/OEM interface could exist outside the examined artifacts. |
| Mitsubishi video output | `ExternalDisplayOutService` creates bottom/main/interrupt full-frame windows on Display 1. `ExternalDisplayApService` exposes control/status callbacks; no `Surface`/frame endpoint was recovered. HondaHack's output is an Android `View` inserted in-process through Xposed. | Existing API17 `Presentation`/`SurfaceView` host remains an isolated admission candidate; it does not gain Honda permission or host ownership. No new adapter added. | High for static paths; ordinary-app Presentation admission, separate Surface compositing, exact priority, and factory restoration are unverified. |
| Warning/status ownership | Saved paired evidence shows physical gauges/status indicators absent from the 800×480 Display 1 capture, consistent with downstream composition, but not enough to locate an aperture. Prior warning-preemption evidence is one bounded case. | Treat all unmeasured and warning/status regions as protected. Keep `safeForHonda() == false`. | Physical pixel transform and general warning priority remain unknown. |
| Recovery | The live forensic snapshot contains an init-started root recovery helper matching the HondaHack-bundled helper. It polls removable storage and may execute a supplied recovery script after startup. This path depends on normal Android init, storage enumeration, and privileged helper execution. Honda service guidance is generic and does not establish a recovery procedure for MY16ADA / VCM30T30 firmware 1.F1A2.45. | Count as a conditional Android-startup recovery opportunity only, not independent recovery or OEM-supported restoration. Do not invoke it. | Static/live-corpus evidence; actual execution, permissions, exact restore payload, partition procedure, and recovery if Android/init fails are unverified. |

## Source-backed technical findings

### Receiver capability boundary

The recovered Honda code registers one car-specific main screen. Its display-info operation selects that main object; generic screen-array capacity and callback stream counters do not create a secondary display path. The proxy stores a single callback table. Campaign 43 demonstrates a *private offline modification seam* for a real display-info function, not a supported plugin ABI. The dictionary can inform offline diagnostics, but its physical dimensions are zero and it is not a negotiated Type111 `VideoConfig`.

Apple's [WWDC19 CarPlay systems session](https://developer.apple.com/videos/play/wwdc2019/252/) describes R15 support as a coordinated contract: displays report physical size and resolution; irregular displays define a view area and nested safe area; the phone can provide parallel H.264 streams with content type associated to each stream. Consequently, adding a second dictionary entry alone would not supply session identity, stream SETUP, independent media ownership, codec configuration, callback lifetime, or teardown. ClarityLink's existing Type111 descriptors and capability plans are explicitly lab models; they must not be promoted to Honda values.

### Prior-art implementation comparison (behavior only)

The source reviews are useful because they show where the additional responsibilities live; they do not supply an authorized Honda ABI:

| Project/source | Actual implementation observation | What it establishes / does not establish |
|---|---|---|
| [LIVI, pinned local source snapshot](https://github.com/f-io/LIVI/tree/dcb78854c59ba621f4d327910dc275da386496b4) | `getInfo.ts` constructs distinct 110 and 111 display entries, including UUID and per-display dimensions/view-area/safe-area data. `cpStack.ts` keeps `screen` and `clusterScreen` plus separate native IDs in each `CpSession`; SETUP dispatch distinguishes 111; session teardown closes each receiver separately. | Concrete example that descriptor, authenticated session, per-stream lifecycle, and renderer coordination are all needed. LIVI's profiles/defaults, authentication helper, protocol version, GPL license, and recent runtime are not Honda/API17 interfaces. |
| [xcertplay](https://github.com/shilapi/xcertplay/tree/3753867f0dd0e5c03490b987fb9df49b8ac96472) / [DiPlay](https://github.com/shihabal3amri/DiPlay/tree/f2d06951b4e8114dbb62f551c12a32a845a3042f) / [PlayPort](https://github.com/youcci/playport), pinned diffs already in `research/carplay/*-type111-differential.md` | Independent receiver stacks create an optional cluster descriptor and separate stream listener/port for 111; DiPlay adds cluster URL and UUID-scoped UI/keyframe controls beyond its xcertplay base. PlayPort retains optional cluster plumbing but does not enable its descriptor by default in the reviewed profile. | The independent video stream has its own listener, codec setup, control, and cleanup. Shared ancestry means these are not independent protocol specifications; none provides session authority to a JMCS extension. |
| [ChairPlay](https://github.com/NumberOneBot/ChairPlay) | Public source project is a receiver application built on DiPlay/xcertplay, rather than a plug-in for a pre-existing OEM session. | Confirms the standalone-receiver integration class, not an additive Honda receiver extension. Its accessory authority cannot be borrowed. |
| [carlink_linux](https://github.com/lvalen91/carlink_linux) | Its capability map separates a second display descriptor and `altScreen` agreement from type-111 VideoConfig/VideoFrame handling and display geometry. Some entries describe newer iOS features and codec behavior. | Confirms that a feature flag or descriptor is only one layer. Newer platform opcode/feature details are not inferred for this 2018 receiver. |
| [Audi/VW MHI2Q AltScreen](https://github.com/luka-dev/mib2q-carplay-rgi/tree/main) | Platform-specific integration uses a receiver hook, separate type-111 frame path, and a dedicated cluster renderer/managed display plane. | Demonstrates a two-adapter architecture can exist on one OEM stack. Hook, service, decoder, plane IDs, and warning behavior are platform-specific and not portable to Honda. |
| [CarWithin](https://github.com/xmz28/CarWithin) | Reviewed project is an iPhone-side virtual accessory that presents its generated CarPlay output to browser/receiver clients. It is not an Android Mitsubishi host extension or a JMCS stream delegate. | Relevant to an iPhone output/virtual receiver architecture only. It does not solve Honda receiver session ownership or cluster Surface admission. |

These source-backed comparisons refine the missing receiver contract: independent display identity/role and geometry; authorized R15 capability agreement; a second SETUP entry and listener; authoritative per-stream VideoConfig and protected media; stream-specific decode/output; and independent failure, reconnect, and teardown while Type110 remains owned by the factory receiver. No existing Honda function exposed by the Campaign 43 callback satisfies those duties.

### Renderer and physical geometry

The Honda rendering owner is `com.mitsubishielectric.ada.app.externaldisplay`. It builds three full-window roots (bottom, main, interrupt) and adds Honda content Views. Its exported service returns no Binder from `onBind`; the separate AP Binder reviewed here has no arbitrary View, Surface, decoded-frame, or H.264 parameter. HondaHack's Xposed hook inserts a regular Android View into the private root. Its casting pipeline transports a bitmap and displays it through an ImageView; it does not establish `MediaCodec` output Surface acceptance by the factory host.

The matching Android 4.2.2 source exposes the public `Presentation` API, but public API availability does not prove that Honda's framework/policy admits a separately signed app on Display 1. Existing `SecondaryDisplayHost` enforces a test-only emulator route and blocks production admission unless an explicit safe policy is present. The host already withdraws on selected-display removal/change and rejects stale generations. No supported Mitsubishi API or evidence-backed source defect justified changing that code in this campaign.

Saved geometry is deliberately kept in separate coordinate spaces:

* 800×480: Android Display 1 logical full-frame layer/capture.
* 584×215: HondaHack meter layout root.
* 584×191 at local y=24: HondaHack bitmap ImageView's local bounds.
* Physical factory Navigation aperture/transform: unknown.

The physical cluster photo includes instrument/status elements that do not appear in the Display 1 capture. This establishes that Display 1 is not a full physical-cluster image, but it does not distinguish a panel mask from a downstream renderer or give a safe overlay rectangle. No photo measurement is promoted to a physical CarPlay viewport.

### Recovery readiness

The preserved corpus includes system/vendor and root-startup snapshots, partition images, and original JMCS/proxy artifacts. That proves possession and integrity of source artifacts only. A new targeted inspection found a boot-started helper in the captured live system that is byte-identical to HondaHack's Mitsubishi recovery helper. It is conditional on Android running far enough to execute the startup helper; it does not establish that the helper or script remains available after JMCS/Android startup failure, that the path is manufacturer-supported, or that any partition can be restored safely. Because the helper is root-capable and consumes removable-media content, it was not run, populated, or described as a public restoration procedure.

Honda's public [service/reprogramming guidance](https://techinfo.honda.com/rjanisis/pubs/web/RJAAI001_J2534.htm) concerns prescribed service processes and does not identify an exact Clarity receiver recovery method. Mitsubishi's [service-information portal](https://www.mitsubishitechinfo.com/epacarb/svcoverview.jsp) describes subscription-gated service documents, but no exact-unit restoration procedure or independent recovery prerequisite was established in the accessible material. No equipment was purchased; no manufacturer account or VIN-specific search was performed.

| Failure state | Demonstrated recovery capability | Result |
|---|---|---|
| JMCS fails while Android reaches normal init | Captured root-startup helper offers a conditional USB script opportunity; not exercised and not a verified restore workflow. | Possible recovery lead; unverified. |
| One or more factory Android services fail | Helper may still run if init reaches the service and USB mounts; recovery script semantics and service dependency are unknown. | Unverified and not independent. |
| Android boot/init fails | The helper cannot be assumed to run. Boot/recovery images are backups; no independent write/restore path was demonstrated. | No proven recovery. |
| Normal diagnostic access unavailable | USB copy alone does not establish bootloader, recovery-mode, or board-level programming access. | Missing exact service interface/equipment/procedure. |

## Implemented code and safety decision

No source implementation changed. The code paths already enforce synthetic-only capability planning, reject production Type111 advertisement, and block Honda display admission while the required warning/display policy is unknown. Changing those gates or serializing speculative coordinates would weaken safety without a recovered contract. `GENUINE_MEDIA_SOURCE_UNAVAILABLE` remains in force and `safeForHonda() == false`.

## Smallest decisive next experiment

The next decisive *engineering input* is a version-matched, OEM-authorized receiver interface definition/sample and display-host admission contract. The receiver material must define authenticated stream identity, negotiated codec/dimensions/physical geometry, buffer ownership, stream teardown, and Type110 isolation. The display material must define authorized caller/signing, logical display/Navigation ownership, physical viewport transform, Surface admission, warning preemption, host/process death, revoke/clear, and restoration. Neither another simulator nor a vehicle-only observation can supply this authority contract.

If those contracts are supplied, the first offline experiment should invoke the documented interface against the isolated archived dependency environment and verify a no-media registration/revoke cycle while stock Type110 behavior remains unchanged. A vehicle Presentation or warning-priority diagnostic is not proposed or authorized in this campaign; it would require independent recovery evidence, technical/safety review, an exact test scope, and separate owner authorization.

## Evidence inventory

Controlling repository artifacts reviewed: `research/native/cl-jmcs-functional-integration-43.md`, `research/native/receiver-multidisplay-audit.md`, `research/display/externaldisplay-api-surface.md`, `research/display/externaldisplay-host-flow.md`, `research/navigation-safe-area.md`, `research/runtime/43t1-r4c-physical-safe-area-and-warning-boundary.md`, `research/runtime/43t1-r4c-honda-display1-ownership-audit.md`, `research/runtime/43t1-r4c-display-permission-signing-audit.md`, `research/hondahack/hondahack-display-path.md`, `research/native/cl-r10c-integration-architecture.md`, and `android/src/main/java/org/claritylink/android/SecondaryDisplayHost.java`.

Private evidence is retained on the USB under `ClarityLinkStudio/research-private` and the HondaHack research corpus; this public report includes no firmware, raw capture, receiver disassembly, credentials, script body, or installation instructions.

**Verification:** documentation-only. `safeForHonda() == false`. No Honda or iPhone operation, privileged write, receiver replacement, firmware modification, recovery invocation, or warning test occurred.
