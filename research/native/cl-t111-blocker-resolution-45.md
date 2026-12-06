# CL-T111 blocker resolution 45 — actual display boundary and TextureView

## Question → method → observation → conclusion → next action

**Question →** Can the existing Honda receiver-created display object support a real offline secondary-capability object, and can an API 17 host-owned `TextureView` provide a lifecycle-safe MediaCodec output surface that is more compatible with Mitsubishi's View hierarchy?

**Method →** Reused Campaign 43 receiver callback and CFLite ownership records; inspected the existing capability augmentation functions, Campaign 44 ExternalDisplayOutService analysis, the preserved API 17 framework artifacts, the decoder-capacity probe, exact Android 4.2.2 AOSP sources, and the existing paired Display 1/cluster captures. Implemented a host-supplied API 17 TextureView adapter and ran its lifecycle test in the preserved ARM API 17 emulator. Reviewed the public HondaHack recovery article and current public repair/service pages without contacting a party or invoking any recovery procedure.

**Observation →** JMCS's observed display-information result is one receiver-owned dictionary borrowed synchronously by the Campaign 43 test callback. The existing augmentation API accepts a display array and builds a *synthetic* `type=111`/UUID entry; no recovered Honda receiver function consumes such an augmented array or establishes a second-session/media lifecycle. The archived framework class inventory contains `TextureView`, `SurfaceTexture`, `SurfaceView`, and `MediaCodec`. Android 4.2.2 source says TextureView is a regular View in a hardware-accelerated window; it does not create SurfaceView's separate window, and its destruction callback is the boundary at which the client must stop use and release its Surface. The existing decoder probe configures MediaCodec with TextureView-backed Surfaces but releases output with rendering disabled. The factory service manifest and window setup do not establish hardware acceleration for its actual external-display roots. Existing physical photos and Display 1 captures are not a calibrated, simultaneous coordinate pair.

**Conclusion →** A host that is already authorized to supply a View can use TextureView as a candidate video target, with explicit Surface borrowing, generation withdrawal, and fail-closed behavior if its window is not hardware accelerated. That is a useful Android component result, not a Mitsubishi admission route or proof of visible video. The Honda capability-object experiment remains blocked at the receiver contract: wrapping a real borrowed dictionary in a locally created array would only test an invented graph, not a graph Honda serializes or accepts. Production advertisement and media authority remain disabled.

**Next action →** Obtain an OEM-authorized receiver contract that consumes an independent display descriptor and defines the additional stream's identity, negotiated format, authority, buffer lifetime, and teardown; separately obtain a documented/authorized way for a host to insert a View into the factory navigation content owner. For geometry, the next observation should pair an unmodified factory Navigation page with a same-time Display 1 capture and a square-on cluster photograph, including visible viewport edges and no injected overlay. Recovery requires an independently usable exact-unit restore procedure or qualified bench service; current records do not prove one.

## Evidence classes

| Finding | Evidence class | Result |
|---|---|---|
| JMCS display-information callback receives a real receiver-created dictionary; callback is synchronous and borrowed | Previously executed offline in Campaign 43; source-backed by `research/native/cl-jmcs-functional-integration-43.md` | Reused, not repeated |
| Honda CFLite constructor/array retain behavior for the observed stock Setup graph | Static analysis in `research/runtime/honda-cflite-ownership-static-audit.md` | Applies to the observed dictionary/array path; does not establish an extensible response-array API |
| Current augmentation accepts a display array and constructs only the synthetic two-field candidate | Source-backed by `src/claritylink-jmcs/native/info_augmentation.c` and its tests | No actual Honda consumer or serialization acceptance identified |
| API 17 framework includes TextureView and SurfaceTexture, plus MediaCodec | Preserved framework class inventory and matching AOSP `android-4.2.2_r1` source | Present in the archived environment; Mitsubishi root acceleration/admission remains unverified |
| API 17 TextureView Surface lifecycle | Executed in the preserved ARM API 17 emulator using a hardware-accelerated test Activity | Surface created, withdrawn, released, detached, and not silently restored until a fresh generation; no video frame was decoded or presented |
| Tegra decoder Surface playback | Existing `DecoderCapacityProbeActivity.java` configures TextureView-derived Surfaces; `releaseOutputBuffer(..., false)` | Establishes prior Surface configuration only, not visible playback |
| Logical and physical geometry | Existing Display 1 frames are 800×480; existing cluster photo is an uncalibrated camera image | No pixel transform, physical navigation aperture, or safe-area dimensions derived |
| Recovery | Public HondaHack article describes a Clarity recovery USB/reboot path; archived helper is Android-startup-associated | Relationship and failure coverage are unknown; not an independent restore route |
| Exact installed-unit part number | Private records mention catalog candidate family only; no confirmed installed label/part number found in the searched text records | Unverified |

## A. Receiver capability object and CFLite ownership

The Campaign 43 handoff proved that an actual JMCS display-information object can cross the private offline receiver-to-DSO seam while the test callback leaves it untouched. Its ownership contract is read-only and synchronous: JMCS/caller retains ownership and releases the object after the call. The Campaign 43 callback is not a Honda production callback.

The current `cl_info_create_type111_candidate()` and `cl_info_create_augmented_displays()` APIs are deliberately synthetic. They require caller-supplied callback tables and a display array; the candidate contains only `type=111` and a synthetic UUID. The real `/info` result used in Campaign 43 is a single display dictionary with an unvalidated default profile, not a recovered accepted list of screen descriptors. No inspected JMCS/CarPlay response path consumes this augmentation result, and no second Type111 setup, session-owned stream, codec-configuration callback, protected access-unit callback, or independent stop/reconnect contract is established.

The ownership audit resolves retain/release behavior only for the particular stock Setup dictionary/array/Type110-entry graph. It does not create a legitimate response extension point. Therefore this task did not mutate the real receiver-created dictionary or construct a local augmented array and call it a Honda-compatible capability object. Doing so would exercise local CFLite allocation while leaving receiver acceptance completely untested. The existing native tests still run as regression checks, but they are synthetic CoreFoundation/Unicorn coverage and are not presented as a real-object construction result.

Required receiver implementation responsibilities remain: display identity/role and negotiated geometry; authority tied to the original legitimate session; an additional stream-specific SETUP/media lifecycle; receiver-owned codec configuration; bounded access-unit ownership; generation/reconfiguration; and independent teardown while Type110 remains unchanged. Campaign 43's display-info callback only establishes a narrow patchable call seam. It does not authorize or carry media.

## B. TextureView output component

`android/src/main/java/org/claritylink/android/TextureViewVideoOutput.java` is a host-supplied view that accepts a strictly increasing host generation. It creates and owns the `Surface` wrapper around TextureView's `SurfaceTexture`, gives the wrapper to a listener as a borrow, and sends a synchronous null-surface callback before releasing the wrapper. The decoder owner must stop/release its use before that callback returns. On texture destruction the adapter invalidates the active generation and releases its Surface; reattaching the view does not resume output until the authorized host explicitly activates a new generation. `withdraw()` hides the last image, stale generation withdrawals are ignored, and a non-hardware-accelerated attached window fails closed.

`SecondaryDisplayHost.HostedContentListener.presentationRoot()` already offers an insertion point for a caller-owned View tree. The new class does not request a window, inject into the Mitsubishi process, bypass permissions, select a physical display, or claim the root is authorized. A future host adapter may provide this View only through an independently documented/approved content interface. It must also supply valid viewport bounds, preserve interrupt/warning ownership, and withdraw promptly when that host revokes the content pane.

The preserved `ExternalDisplayOutService` manifest has no explicit `hardwareAccelerated` declaration. Its WindowManager root creation uses the service's private external-display roots and sets ordinary window type/flags, but the archived application metadata and runtime window state do not establish a hardware-accelerated root. Android 4.2.2's TextureView source expressly requires a hardware-accelerated window and draws nothing when software-rendered. The component therefore checks the live View's acceleration state and refuses output if false; only an actual host-controlled runtime observation can settle compatibility for those Mitsubishi roots.

The TextureView lifecycle test is in a separate permissionless instrumentation APK whose test-only Activity opts into hardware acceleration. The existing PaneLease instrumentation APK remains component-free. This proves API 17 framework lifecycle and Surface ownership under the test host, not the Mitsubishi host. The test does not feed a decoder, count frame submissions, measure scanout, test the physical cluster, or establish warning precedence.

### Exact AOSP contract used

- [Android 4.2.2 `TextureView.java`](https://github.com/aosp-mirror/platform_frameworks_base/blob/android-4.2.2_r1/core/java/android/view/TextureView.java): TextureView is a normal View, requires a hardware-accelerated window, and supplies the SurfaceTexture create/size/destroy callbacks.
- [Android 4.2.2 `SurfaceView.java`](https://github.com/aosp-mirror/platform_frameworks_base/blob/android-4.2.2_r1/core/java/android/view/SurfaceView.java): SurfaceView has its own Surface/window lifecycle and separate composition behavior.
- [Android 4.2.2 `MediaCodec.java`](https://github.com/aosp-mirror/platform_frameworks_base/blob/android-4.2.2_r1/media/java/android/media/MediaCodec.java): the decoder accepts a Surface in `configure()`; output is rendered only when a dequeued output buffer is released with `render=true`.

## C. Geometry and display ownership

The saved Display 1 captures are logical 800×480 images. A paired factory navigation record includes a 960×1280 camera photo, while HondaHack content bounds previously observed in source are 584×215 with a local image area at y=24 and 584×191. Those dimensions refer to different spaces: Android display, camera photo, Mitsubishi local View, and captured casting bitmap. The files do not encode a camera calibration, panel-plane transform, active pixel boundary, or safe-area measurement. A recognizable map image alone cannot establish physical panel scale or crop, especially when capture timing and camera perspective are not fixed. No display geometry is inferred from these values.

The preserved ExternalDisplayOutService source owns full-window bottom, main, and interrupt roots and inserts its Views into those roots. Its state and interrupt paths select which factory content is shown. This is evidence of a View-composition pathway and warning/status ownership, not permission to add another View. Existing exported Binder/control surfaces reviewed in prior campaigns do not expose an arbitrary View, Surface, decoded frame, or H.264 endpoint. HondaHack's observed in-process View insertion is evidence the root is technically composable, but its proprietary mechanism is not an integration API and its ImageView bitmap path is not a MediaCodec Surface contract.

**Missing measurement:** a same-time pair of the logical Display 1 factory Navigation frame and a square-on physical cluster photograph with the active navigation viewport edges visible. Any future observation must avoid overlays or warning triggers, preserve the unchanged factory page, be stationary, and follow separate technical review and one explicit owner-approved session scope. It has not been prepared for execution or run here. Camera position/calibration and visible physical boundaries must be recorded so that a transform can be estimated without treating the 800×480 logical canvas as the physical instrument cluster.

## D. Recovery

The [HondaHack recovery article](https://www.autohack.org/how-to-recover-your-system-if-it-fails-to-start/) is explicitly for Civic, CR-V, and Clarity. It describes preparing a FAT32 USB with its recovery script, rebooting the unit, and expecting a recovery-mode reboot. It does not describe which boot stage runs the script, which firmware/partition images it restores, how it behaves when init or Android cannot start, or how to verify successful restoration. The locally archived HondaHack-associated helper is in an Android-startup path; the relationship between that helper and the article's public script was not proven. Neither artifact was executed.

The searched private text records contained candidate part-number references (A74/A75/A76) but no confirmed installed-unit label. Do not identify the installed unit from a catalog supersession chain. H&R Auto Radio's current site advertises Mitsubishi radio repair and Honda cluster service, but does not identify the MY16ADA/VCM30T30 Clarity unit, a bench restoration procedure, or an independent nonboot recovery capability. [Honda TechInfo](https://techinfo.honda.com/) currently directs to a sign-in portal; no exact-unit restoration procedure was obtained. No contacts, purchases, firmware operations, or vehicle writes were made.

Independent recovery readiness remains **unproven**. The precise missing dependency is a version/part-number-matched, independently operable restoration method and evidence that it works when normal Android/init/JMCS are unavailable, including its required service fixture, authorized recovery image, and verification steps. A backup archive by itself is not a restoration path.

## Verification record

Executed on the USB Campaign 45 working tree; build and logs remained under the USB Studio `tmp/cl45` directory:

- `bash tools/build_cl_honda_111_pane_test_apk.sh ...` and `bash tools/build_cl_honda_111_textureview_test_apk.sh ...` — passed API 17 Java compilation, D8, APK packaging, signing, and permission checks. Both scripts select the installed Build Tools version via `CL_IMP_03_BUILD_TOOLS_VERSION` (default 36.1.0); the previous hard-coded 35.0.0 path did not exist on this USB SDK. The original PaneLease APK remains component-free; the dedicated TextureView APK declares only its isolated test Activity and requests no permissions.
- `adb -s emulator-5556 shell am instrument -w -e class org.claritylink.android.TextureViewVideoOutputLifecycleTest org.claritylink.panelease.test/android.test.InstrumentationTestRunner` — **1 test passed** on the existing API 17 ARM guest after the older USB emulator package booted it. It verified non-null valid Surface creation, stale generation handling, withdrawal and wrapper release, detach invalidation, and fresh-generation-only reattachment.
- `adb -s emulator-5556 shell am instrument -w -e class org.claritylink.android.TextureViewVideoOutputLifecycleTest org.claritylink.textureview.test/android.test.InstrumentationTestRunner` — **1 TextureView lifecycle test passed** in the dedicated test APK.
- `adb -s emulator-5556 shell am instrument -w org.claritylink.panelease.test/android.test.InstrumentationTestRunner` — **7 existing PaneLease tests passed** in the unchanged component-free test APK.
- Native regression: `python -m pytest -q tests/jmcs/native/test_info_augmentation.py tests/jmcs/native/test_info_augmentation_arm.py tests/jmcs/native/test_honda_setup_bridge.py` — **3 passed, 3 skipped**. These cases are not actual Honda object construction.
- Configured repository suite: `bash tools/run_tests.sh` — **2,858 passed, 34 skipped, 68 subtests passed**; self-locator smoke 3/3; all configured JavaScript checks passed; `git diff --check` passed.
- `tools/check_source_discovery.py` — passed with 0 ignored source files. `tools/check_repo_health.py` reports the same six baseline findings when run at Campaign 44 PR #199's base: one stale CL-R0 hash and five legacy unindexed reports; Campaign 45 adds no new health finding. The unconfigured root `python -m pytest -q` collection is not the repository's configured suite and stops on two pre-existing duplicate test module basenames; `tools/run_tests.sh` is the configured full suite and passed.

The current API 37 emulator could not run ARM or x86 API 17 images on the Apple Silicon host. Reusing the preserved Android Emulator 30 package resolved that environment issue; no image or toolchain was recreated. The successful instrument run is framework lifecycle evidence only. No decoder frame was rendered, no independent physical scanout was observed, and no Honda hardware test occurred.

## Safety and availability

No Honda connection, physical vehicle action, app injection, receiver modification, firmware operation, warning trigger, or authentication change occurred. `safeForHonda() == false`. `GENUINE_MEDIA_SOURCE_UNAVAILABLE` remains unchanged. Independent review and vehicle display-host admission remain outstanding.

## References

- [HondaHack recovery article](https://www.autohack.org/how-to-recover-your-system-if-it-fails-to-start/)
- [H&R Auto Radio repair/remanufacturing services](https://www.hrautoradio.com/services/repair-remanufacturing/)
- [Honda TechInfo](https://techinfo.honda.com/)
- Existing local source records: `research/native/cl-jmcs-functional-integration-43.md`, `research/runtime/honda-cflite-ownership-static-audit.md`, `research/native/cl-jmcs-secondary-display-44.md`, and `research/probes/decoder-capacity/src/org/claritylab/decoderprobe/DecoderCapacityProbeActivity.java`.
