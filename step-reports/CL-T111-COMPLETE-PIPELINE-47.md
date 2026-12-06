# CL-T111 Complete Pipeline 47

## Result

The existing receiver/provider path now drives a host-owned `TextureView` in
the API 17 ARM laboratory. The run used deterministic synthetic Type110 and
Type111 fixtures; it is not genuine CarPlay media and does not establish Honda
Display 1 admission or physical scanout.

## QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION

**Question.** Can the existing persistent provider and `ReceiverGeneration`
deliver independent streams through JNI and MediaCodec to the Presentation's
TextureView, and can Type111 be withdrawn without interrupting Type110?

**Method.** Built the current JNI library for ARMv7/API17 and the R7C2 test APK
from this worktree. On the existing API 17 ARM emulator, enabled a temporary
Android 800×480 overlay display, launched the existing integrated-media case,
and restored the original overlay setting after the run. The test submits
synthetic access units through `AuthorizedMediaProvider`, performs a
60-second dual-stream soak, reads the TextureView content with
`TextureView.getBitmap()`, withdraws the TextureView Surface, and checks
secondary teardown, stale-frame rejection, primary continuity, EOS and cleanup.

**Observation.** A final fresh receipt reports `RESULT=PASS`, Dalvik/API 17,
logical displays 0 and 9, and a green fixture readback of RGB (0, 130, 0).
The 60,049 ms soak accepted 1,149 Type110 and 1,149 Type111 access units
(38.268 aggregate AU/s) and recorded 1,149 Surface submissions for each. Its
provider-ingress p95 was 80,179 microseconds for Type110 and 75,505
microseconds for Type111. On Type111 withdrawal, provider close returned true
before releasing its Surface handle; the receiver reported one remaining
stream and decoder (Type110), rejected a delayed Type111 unit, and kept Type110
active. Primary EOS and zero-resource final teardown passed. Display 9 was a
temporary emulator overlay, not a Honda display.

One earlier post-change run failed the withdrawal resource-count assertion.
Two subsequent executions passed with explicit close-result and stream/decoder
counts in the receipt. No lifecycle behavior changed between that failure and
those passes, so this remains an intermittent test observation, not a proven
fix to its cause. Each execution restored the prior overlay setting to
`invalid` and removed the test APK.

**Conclusion.** The synthetic connection from persistent provider ingress
through the existing receiver and MediaCodec to TextureView framework content
is executed end to end in the API17 ARM emulator. `getBitmap()` confirms
SurfaceTexture content; it does not confirm WindowManager composition or
physical panel scanout. No genuine Type111 stream was used.

**Next action.** Obtain a documented, legitimately authorized JMCS secondary
media callback carrying the session/stream identity, receiver-owned negotiated
format, codec configuration, access units, timestamps and teardown lifecycle.
Separately establish ordinary-app admission and warning-safe ownership on the
exact Honda unit before any physical presentation.

## Implementation

- `AuthorizedMediaProvider::close_stream` retires a bound stream, discards its
  queued units, calls the existing `ReceiverGeneration::close_stream`
  synchronously, and retains its generation floor for monotonic re-admission.
  Closing Type111 leaves Type110 and its queued ownership intact.
- `nativeTestProviderCloseSecondary` exposes that operation only for explicit
  synthetic laboratory receivers. It does not grant production authorization.
- The focused R7C2 integrated case hosts a fresh
  `TextureViewVideoOutput` through `SecondaryDisplayHost.HostedContentListener`
  and waits for that Presentation Surface before starting. Surface withdrawal
  uses the persistent provider close boundary before releasing the borrowed
  Surface. The other R7C2 lifecycle cases retain their existing SurfaceView
  path.

## Existing Honda display boundary

The repository's archived Mitsubishi interface analysis distinguishes the
control plane from Android pixel composition. `ExternalDisplayApService`
exposes status, meter, channel, information and interrupt controls; its
recovered Binder methods do not accept video buffers or a `Surface`.
`ExternalDisplayOutService` owns Display 1 WindowManager roots; its exported
service does not return a Binder, and `InterfaceWindow` root/add-view methods
are in-process APIs. HondaHack demonstrates regular Android View composition
inside that host using Xposed access. None of this establishes that an ordinary
standalone ClarityLink APK may own a window on Honda Display 1.

This campaign adds no Honda firmware or framework artifact request. The
existing private framework/application corpus supports the control-plane and
host-flow analysis. The missing evidence is a reviewed runtime observation on
the exact unit showing whether an ordinary app can create and retain an
independent Display 1 window while preserving factory content and interrupt
priority. The API17 emulator overlay cannot answer that Honda-specific
admission question.

## Authorization and safety limits

The exercised ingress is the explicitly synthetic `nativeTestProviderIngestAt`
JNI path. No authorized production JMCS Type111 callback or genuine encoded
media source is available in this campaign. Maintain
`GENUINE_MEDIA_SOURCE_UNAVAILABLE`; do not infer CarPlay authorization from
this lab result. No vehicle operation or modification occurred. Maintain
`safeForHonda() == false`.

## Verification

- Native `authorized_media_provider_test`: pass, including stream-scoped
  secondary close, queue ownership, monotonic generation, and primary
  continuity.
- `tools/build_r7c_android_api17_armv7.sh`: pass using the existing API17
  ARMv7 toolchain and USB-resident FFmpeg build artifacts.
- `tools/build_r7c2_test_apk.sh` with `R7C2_ABI=armeabi-v7a`: pass; APK v1
  signature verified.
- The integrated test Activity was launched on the already-running API17 ARM
  emulator with `adb shell am start ... R7C7LifecycleGuardActivity --es
  r7c6Case integrated-mediacodec`. Runtime receipts are retained in ignored
  USB `build/r7c2/runtime/pipeline-47/` artifacts. The standard runner refuses
  a pre-existing ADB target, so the focused run used explicit emulator
  identity checks and restored the original overlay value in a `finally`
  cleanup. No Honda display was involved.
- Configured repository regression: `tools/run_tests.sh` passed **2,858
  tests, 34 skipped, 68 subtests** in 190.45 seconds, then passed the
  self-locator smoke (3 tests), simulator checks and whitespace check using
  the existing USB Python environment.
- `tools/test_r7c_java_api17.sh`: all eight Java API17 contract tests passed.
- `tools/check_source_discovery.py --repo <worktree>`: `IGNORED_SOURCE_COUNT
  0`. `tools/check_public_safety.py --all --head HEAD`: 1,663 tracked files
  passed the whole-tree audit. The staged-scope gate is rerun at publication.
- `tools/check_repo_health.py` remains red on pre-existing repository state:
  one CL-R0 review-scope hash mismatch and five milestone reports missing from
  the documentation index. These paths are outside this task scope and were
  not changed.
