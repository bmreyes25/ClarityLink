# CL-T111-CIVIC-DISPLAY-INTEGRATION-46 — standalone display boundary

## Question → Method → Observation → Conclusion → Next action

**Question →** Can ClarityLink own an ordinary Android presentation window on the Clarity's external Display 1, with Mitsubishi services managing display-content ownership separately from Android pixel composition, and can that path be connected to the existing Type111 renderer?

**Method →** Reviewed the Civic developer's public post and follow-up, fetched the exact AOSP `android-4.2.2_r1` `DisplayManager`, `Presentation`, and `PhoneWindowManager` sources to USB temporary storage, inspected the preserved Clarity display/window/SurfaceFlinger captures, and re-read the checked-in Mitsubishi and ClarityLink display boundary reports and current renderer code. No vehicle command, app installation, external contact, or service call was made.

**Observation →** The Civic report is consistent with a split control/render model: its author says an app sends a startup signal to transfer cluster rendering and reverses it when the app is killed, while Android renders its own custom content on the exposed 800×480 display. Android 4.2.2's `DisplayManager.getDisplays(DISPLAY_CATEGORY_PRESENTATION)` filters by display type and includes HDMI; it does not require `FLAG_PRESENTATION`. Existing Clarity capture identifies Display 1 as an 800×480 HDMI logical display on layer stack 1. In that same capture, three full-screen ExternalDisplayOutService windows occupy Display 1 as type 2006 (`TYPE_SYSTEM_OVERLAY`); the service creates them through the display-specific `WindowManager`, owns their View roots and warning/interrupt lifecycle, and removes/recreates them on display removal/addition. Its separate exported AP Binder contains control/status methods, not a pixel or Surface transport. ClarityLink already has a `Presentation` candidate and host-supplied `TextureViewVideoOutput`, but the candidate uses a `SurfaceView`; the TextureView is not yet wired into that Presentation host. No production Type111 access-unit source is connected to the provider, and the production authority gate remains fail-closed.

**Conclusion →** A standalone app window is a technically plausible Clarity architecture and does not require a Mitsubishi Binder pixel endpoint. The Clarity's HDMI display is eligible by the stock API-17 presentation-category rule, so the absent `FLAG_PRESENTATION` text in its saved dump is not a blocker. This is not proof that the Honda WindowManager admits a third-party Presentation or that its pixels can be visible while Honda's higher-layer full-screen roots are active. The Civic report makes a separate content-ownership handoff plausible, but does not publish the signal contract, caller permission, lifetime/failure semantics, or prove Clarity compatibility. Genuine Type111 end-to-end video remains blocked at the authorized receiver-owned media handoff; changing the display host cannot create that source.

**Next action →** Keep the physical path disabled. For the next offline integration change, adapt the existing `SecondaryDisplayHost` so a host-supplied `TextureViewVideoOutput` can be the Presentation's actual video child and report surface loss to the existing decoder owner, then run the existing API-17 ARM lab with a deterministic fixture. Separately, the receiver work needs a documented/permitted Type111 callback contract containing stream authority, negotiated format, buffer ownership, generation and teardown. A Honda admission observation would require its own review, exact owner authorization and independent recovery evidence; no live display handoff is authorized by this result.

The existing API-17 ARM emulator was queried rather than restarted or rebuilt: `ro.build.version.sdk` is `17`, but `dumpsys display` lists only the built-in Display 0 and no external/Presentation display. The USB AVD inventory has three API-17 profiles; all have multi-display disabled or zero-width/height secondary display slots. Therefore no preserved emulator can exercise a standalone Presentation on Display 1. No fake display was added, and no scanout claim is made.

## Evidence matrix

| Boundary | Evidence | What it establishes | What it does not establish |
|---|---|---|---|
| Android presentation eligibility | Exact AOSP 4.2.2 `DisplayManager.java`: presentation category gathers `TYPE_WIFI`, `TYPE_HDMI`, and `TYPE_OVERLAY`; `Presentation.java` creates a dialog attached to the supplied `Display`. | A stock API-17 HDMI display can be discovered as a Presentation candidate without the later `FLAG_PRESENTATION` bit. | Honda's vendor-patched framework, permission policy, window admission, z-order, or physical visibility. |
| Clarity logical output | Preserved read-only capture from 2026-09-26: Display 1, type HDMI, `800×480`, layer stack 1, secure/protected buffers; no `FLAG_PRESENTATION` label. | The target is a logical HDMI display with the type expected by stock API-17 Presentation enumeration. | Its navigation viewport, physical crop, type flag source implementation, or a third-party window on it. |
| OEM render owner | Preserved ExternalDisplayOutService APK/ODEX and source analysis: service enumerates displays, selects the last display, creates a display-context WindowManager, creates full-screen bottom/main/interrupt roots, and adds Honda Views. | OEM content ownership and Android window composition are separate from the external-display AP control service. | That “last display” selection is a supported extension contract, or that Honda accepts an app-owned alternative. |
| Window stack | Saved WindowManager capture shows three 800×480 type-2006 ExternalDisplayOutService windows on Display 1, with drawn surfaces. A separate Mitsubishi window is lower in the captured stack. Exact AOSP 4.2.2 `PhoneWindowManager` assigns application-window type range layer 2 and `TYPE_SYSTEM_OVERLAY` layer 18. | The OEM owns active full-frame window layers. Under the matching AOSP default layer policy, an ordinary Presentation application window is below type-2006 roots and cannot be assumed visible over them. | Whether Honda modified this policy or whether the Civic-style takeover signal hides/relinquishes the roots on the Clarity, or how warning views are arbitrated during such a handoff. |
| AP service | Archived `ExternalDisplayApService` and `ExternalDisplayLib` Binder interface expose LVDS/display/menu/interrupt/status/control operations. No method transports a View, Surface, SurfaceTexture, Bitmap, encoded access units, or decoded frames. | A control-plane interface exists; no pixel-transport endpoint was found in the reviewed interface. | That no separate Android window route exists. Nor does the interface review authorize invoking control methods. |
| HondaHack rendering | Existing traced implementation inserts an Android View/ImageView into the ExternalDisplayOutService process; saved captures correlate its output with Display 1. | Android View composition can reach the cluster through the OEM host. | A supported cross-process View API, direct Type111 video, or a third-party standalone window path. |
| Civic standalone report | Reddit post and author follow-up: author reports custom Views on the 800×480 exposed display, a startup/exit cluster signal, root-assisted ADB app install, and a manually reduced display region. Author describes the code as a prototype and expressed intent to publish after cleanup, without a date. | Concrete developer-reported prior art for control-plane handoff plus Android-rendered custom content. | Independently verified Clarity behavior, source availability, exact method/permission, crash recovery, warning precedence, or video playback. |
| Type111 source | Existing receiver/provider reports: prior lab iPhone negotiation was observed; retained evidence is redacted metadata, not an authorized encoded-media fixture. The JNI synthetic provider is lab-only; production authentication remains unavailable/fail-closed. | The decoder and renderer can be prepared behind existing interfaces. | A legitimate production Type111 session/callback or any genuine access unit delivered through ClarityLink. |

## Mitsubishi control and rendering split

The inspected system has distinct responsibilities:

1. **Physical/logical output:** the head unit exposes HDMI Display 1; the ExternalDisplayOutService chooses a display context and manages the OEM output windows.
2. **OEM content ownership:** ExternalDisplayOutService binds to Mitsubishi AP services as a client, reacts to content, call, interruption and display events, and owns bottom/main/interrupt View roots. `onDestroy` removes content and unregisters listeners; display removal removes roots and clears the WindowManager; display addition is delayed before window recreation and content resume.
3. **Android composition:** WindowManager associates windows with display 1 and SurfaceFlinger/HWC composes their surfaces into layer stack 1. A separate app Presentation would submit its own Android window surface here; it would not send video through the AP Binder.
4. **Warning priority:** Honda's own interrupt root is a separate full-screen overlay managed with factory status/content. The existence of this plane is established; its priority during an independent app takeover is not. No third-party Presentation may be treated as warning-safe until a supported arbiter or equivalent evidence exists.
5. **Geometry:** logical `800×480` is confirmed. The navigation aperture and cluster-side crop remain unknown; the Civic developer independently reports only a small portion of the same-sized logical canvas visible. Logical size is not a physical navigation rectangle.

In the saved Clarity window capture, the ExternalDisplayOutService roots are type 2006 and active over the full display. A normal Presentation is not a replacement for the owner handoff. The safe standalone design would need an authorized control-plane transition that (a) grants/requests the intended content slot, (b) preserves or independently arbitrates factory warnings, (c) expires/restores on explicit stop, process death, service death and display removal, and (d) cannot strand the cluster in an unowned state. The Civic post supplies none of those exact contracts.

## Existing ClarityLink connection points

- `SecondaryDisplayHost` creates a `Presentation`, receives display-removal/change events, withdraws its Surface, and keeps Honda presentation disabled unless its policy is satisfied. The production `safeForHonda()` remains hardcoded false.
- The Presentation candidate currently attaches a `SurfaceView`. Its `HostedContentListener` exposes the Presentation root for host-supplied content.
- `TextureViewVideoOutput` is an API-17 host-supplied View that creates a codec `Surface`, requires a hardware-accelerated attached window, emits a synchronous loss callback before releasing its wrapper, and rejects stale generations. Campaign 45's runtime evidence tested Activity-hosted Surface lifecycle, not TextureView inside Presentation or visible playback.
- `Api17SurfaceH264Decoder` accepts a Surface and fixture access units, but the public JNI MediaCodec route is explicitly synthetic-lab-only. Existing NativeBridge and `ReceiverGeneration` do not establish a genuine JMCS Type111 media source.

The native receiver and provider tests do not overcome that source gap: the provider's only available ingress from this campaign's inspected bridge is test-only, and the Honda setup adapter refuses unresolved/synthetic binding provenance for production. The display route and receiver media authority remain two separate unconnected boundaries.

The missing rendering connection is narrow: the Presentation host needs to host the TextureView as its content and feed that View's Surface to the existing decoder lifecycle instead of a second SurfaceView. That can be tested offline with deterministic bytes. It still cannot be represented as CarPlay authority or Honda admission.

## Prior-art status

- The Civic post is developer-reported and remains the most directly relevant standalone-app example found. The linked account stated the APK was a prototype and would be shared after cleanup. No public source, release, app package, exact service method, or public implementation write-up was found in the investigated material.
- A GitHub project with the same `alexpotv` account, `9CarPlay`, contains iAP/USB head-unit investigation tooling. No repository evidence links it to the Civic cluster renderer; it is not treated as that app's source.
- DiPlay's BYD navigation document describes structured guidance metadata delivered to supported BYD factory services, not Android video-window ownership. Its service/protocol calls are vendor-specific and are not transferable to Mitsubishi.
- DiPlay-GeeLy is a Geely-specific DiPlay adaptation; it establishes the need for vehicle-specific integration but no Mitsubishi interface.
- `ic1101` is useful Civic/Mitsubishi/Andromeda platform background; its public repository is not the reported standalone cluster APK.
- Current Android Automotive documentation describes newer AAOS APIs and architecture; it is conceptual only for this API-17 target. The decision above uses the matching Android 4.2.2 framework source instead.

## Artifact inventory and missing evidence

The USB corpus already contains the original Clarity ExternalDisplayOutService APK/ODEX, ExternalDisplayApService APK/ODEX, ExternalDisplayLib JAR/ODEX, VideoManagerApService package, Navigation package and framework/service/policy artifacts. The firmware tree and matching live capture records are already present. No additional full firmware extraction is requested.

The remaining gap is not a missing binary. It is runtime evidence for ordinary-app Presentation admission and z-order, plus the documented/authorized Mitsubishi ownership transition and its warning/process-death restoration behavior. A private matching-framework dump or decompile cannot alone prove the live WMS decision for a ClarityLink-signed app.

## Smallest decisive next observations

### Offline first

On the existing isolated API-17 ARM lab, connect `SecondaryDisplayHost` → `TextureViewVideoOutput` → existing MediaCodec decoder in one test-only path. Use deterministic H.264 only. Record TextureView surface creation/loss, decoder input/output, generation, and teardown. Explicitly label output as decoder submission; do not claim scanout or genuine media. This closes an actual inter-component gap without another receiver model.

The current USB AVD inventory contains no API-17 secondary display profile. Do not spend this campaign creating/reconfiguring an emulator or adding a virtual-display shim. This is not a reason to repeat the TextureView Activity lifecycle test, which Campaign 45 already passed. The next test opportunity needs either a supported emulator profile already on USB or a separate approved Honda observation; neither was available/executed here.

### Existing-capture comparison; no new vehicle action

The private USB acquisition already has eight adjacent state folders: disconnected, CarPlay home, Apple Maps open, Apple Maps routing, route with center music, factory cluster Navigation, HondaHack casting, and disconnected again. Separate HondaHack captures also contain Advanced Meter and screen-casting states. Reuse their paired DisplayManager, WindowManager, SurfaceFlinger, activity/service and Display 1 capture files. No Android Auto state appears in the reviewed 2026-09-26 sequence. Compare only: (1) whether logical Display 1 exists and its display type/layer stack/size; (2) which process owns each Display 1 window, its window type, base/animation layer, frame, visibility and whether it has a surface; (3) whether OEM root windows remain drawn or change visibility across the listed states; and (4) whether the physical photo shows a change that is absent from the logical 800×480 capture. Do not infer a crop or app admission from a photo without a common calibrated reference.

This comparison can establish whether existing captures show any state where the OEM windows relinquish the layer stack and whether a current capture is missing. It cannot establish a standalone application's permission/admission or a transition contract. If a new parked Level-2 read-only session is later reviewed and approved, it should target only the already authorized endpoint and collect `dumpsys display`, `dumpsys window`, and `dumpsys SurfaceFlinger` in the unchanged factory Navigation state, paired with a same-time square-on photograph. Record exact firmware identity, retain raw output privately on USB, stop on any unexpected display/warning/audio change, and make no `su`, service call, install, window launch, ownership change, or warning trigger. Restoration is ordinary return to the preexisting display state only; if that state changes unexpectedly, stop and use only an independently established recovery route. This proposal is not an authorization and does not prove app admission.

### Honda later; not authorized or executed

After independent restoration evidence and separate technical review, a bounded, stationary observation would first query the existing authorized display metadata (`getDisplays(PRESENTATION)`, display type/flags/geometry) and correlate a read-only WindowManager/SurfaceFlinger snapshot with an unchanged factory Navigation state. It must not call LVDS/control methods, show a new window, install an APK, alter ownership, or trigger an interrupt. This read-only comparison would validate the runtime category and current ownership only; it would **not** prove third-party Presentation admission. A later admission test is a display-ownership change (Level 3 under AGENTS.md) and needs its own safety review, exact owner authorization, warning arbiter, and independently proven recovery. Do not schedule or execute it from this report.

## Safety and status

No vehicle operation, display takeover, warning trigger, privileged write, new APK installation, authentication change, or external contact occurred. `GENUINE_MEDIA_SOURCE_UNAVAILABLE` remains. `safeForHonda() == false` remains. The factory Type110 path is unchanged. This analysis does not establish Honda compatibility or physical scanout.

## Primary references

- [Civic standalone cluster prototype and follow-up](https://www.reddit.com/r/CarHacking/comments/1sxco3r/10th_gen_honda_civic_gauge_cluster_hack/)
- [AOSP 4.2.2 `DisplayManager.java`](https://android.googlesource.com/platform/frameworks/base/+/android-4.2.2_r1/core/java/android/hardware/display/DisplayManager.java)
- [AOSP 4.2.2 `Presentation.java`](https://android.googlesource.com/platform/frameworks/base/+/android-4.2.2_r1/core/java/android/app/Presentation.java)
- [AOSP 4.2.2 `PhoneWindowManager.java`](https://android.googlesource.com/platform/frameworks/base/+/android-4.2.2_r1/policy/src/com/android/internal/policy/impl/PhoneWindowManager.java)
- [DiPlay BYD navigation integration](https://github.com/shihabal3amri/DiPlay/blob/main/docs/BYD_NAVIGATION.md)
- [DiPlay-GeeLy](https://github.com/tianwenbro/DiPlay-GeeLy)
- [ic1101 Honda Civic reverse-engineering repository](https://github.com/librick/ic1101)
- [Current Android Automotive display overview](https://source.android.com/docs/automotive/displays) (newer than this API-17 target; context only)
