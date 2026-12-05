# CL-T111-RECEIVER-INTEGRATION-35 — API17 integrated receiver pipeline

## Closeout

**QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION**

Can the existing ClarityLink receiver core drive the API17 ARMv7 MediaCodec
adapter and separate Android logical displays? I added a per-stream decoder
factory seam to `ReceiverGeneration`, connected it to API17 `MediaCodec` via a
lab-only JNI bridge, and ran it in the preserved ARM guest. Type110 and Type111
synthetic H.264 reached separate decoder instances and separate display-backed
Surfaces through the core's normal admission/identity path. Secondary failure,
restart, stale generation, EOS, and cleanup passed. No authenticated genuine
media source or Honda integration contract was available; continue the
receiver core and wait for a legitimate media provider before claiming genuine
Type111 operation.

## Implementation

- `native/include/claritylink/receiver.hpp` and `native/core/receiver.cpp` now
  expose an optional `EncodedVideoDecoderFactory` behind the existing
  `ReceiverGeneration::setup`/`ingest` lifecycle. The existing FFmpeg path
  remains the default. Per-stream decoder ownership, stream identity, session
  generation, security-provider boundary, secondary failure isolation, EOS,
  teardown, and resource counts stay in the existing core.
- `native/platform/android/jni_bridge.cpp` adds an API17 Java decoder factory
  bridge and timestamped synthetic ingress. MediaCodec factory injection,
  synthetic ingress, EOS, and single-stream restart are restricted to
  explicit lab receivers. Production creation still uses
  `UnavailableAuthenticationAuthority` and fails closed.
- `android/src/main/java/org/claritylink/android/Api17SurfaceH264Decoder.java`
  validates Annex-B NAL headers, rejects stale timestamps/generations, bounds
  access units and synchronous waits, submits codec output to a borrowed
  Surface, drains EOS, and releases codec resources without releasing the
  Surface owner. `Api17SurfaceH264DecoderFactory.java` creates independent
  Type110 and Type111 instances and supports recreation after stream teardown.
- `R7C2RuntimeActivity` adds a focused integrated mode using the existing
  receiver and Presentation harness. It exercises distinct 32×32 red and
  64×64 green fixtures, malformed Type111 isolation, Type111 re-admission,
  stale-generation rejection, EOS, and native/JNI resource cleanup. A new
  four-frame red fixture supplies enough access units to observe delayed
  decoder output.
- The ARMv7 R7C2 build now packages its test-diagnostic JNI hooks and can select
  `armeabi-v7a`; Build Tools 36.1.0 is selected by default because 35.0.0 is
  absent from the preserved USB SDK. The APK manifest is debuggable only in
  this offline test target so its private result file can be read.
- `tools/legacy_api17_armv7_lab.py` provides `prepare`, `start`, `health`, and
  `stop`. It verifies pinned emulator/image hashes, preserves the AVD and its
  data, refuses pre-existing ADB targets, addresses only its owned emulator
  serial/PID, checks guest/API/ABI/boot/package-manager/display state, records
  virtual CPU features, and restores the overlay setting at shutdown.

No Mitsubishi archive, Honda firmware/library, private capture, credential,
or personal vehicle identifier was added to public Git.

## Executable results

Evidence classes remain separate:

| Class | Observation |
|---|---|
| `SYNTHETIC_HOST` | `sh tools/build_r7b_host.sh` passes, including the injected decoder-factory path, primary continuity after secondary failure, independent secondary restart/EOS, existing 100 FFmpeg lifecycle cycles, malformed input, and fail-closed production authentication. |
| `NATIVE_ARM_LAB` | API17 ARMv7 library rebuilt with NDK r23c, API17 target, `armeabi-v7a`, ARMv7-A and VFPv3-D16 flags; JNI factory symbols verified in the built library and packaged APK. |
| `ANDROID_API17_LAB` | Legacy ARM guest reports Android 4.2.2, SDK 17, `armeabi-v7a`, `sys.boot_completed=1`; PackageManager is ready. Guest CPU reports ARMv7, VFPv3/VFPv4 and no NEON. Overlay display ID 1 is distinct from primary ID 0. The API17 APK installed and executed through `ReceiverGeneration::ingest`. |
| `GENUINE_IPHONE_LAB` | `GENUINE_MEDIA_SOURCE_UNAVAILABLE`. Step 43P's negotiation evidence was not repeated. No genuine encoded access unit was received or played by this pipeline. |
| `HONDA_STATIC_ANALYSIS` | Existing `.45` codec metadata advertises NVIDIA H.264 OMX components and includes NVIDIA OMX/Stagefright/EGL/GLES libraries. This does not prove the selected decoder, hardware acceleration, profile limits, two-decoder capacity, or availability to a third-party app. Existing Mitsubishi ExternalDisplay AP Binder evidence exposes control/status callbacks, not pixels/Surface/H.264; `ExternalDisplayOutService.onBind` returns null. |
| `HONDA_RUNTIME` | Not performed, as required. |

The final focused Android receipt was:

```text
RESULT=PASS
RUNTIME=Dalvik API=17
displays=0,1
Type110 32x32: 4 access units, 3 output Surface submissions
Type111 64x64: 2 access units, 1 output Surface submission
Type111 re-admission: 2 access units, 2 output Surface submissions
Type111 failure isolation=PASS; stale generation=REJECTED; EOS=PASS; cleanup=PASS
```

The integration test confirmed decoder output release to the two separately
owned Surfaces. Android 4.2.2 did not provide a practical independent
readback of overlay-display pixels in this harness, so actual visible frame
content/scanout is **not proven**. Different deterministic fixtures, display
IDs, decoder instances, Surface associations, and output submission counts
establish pipeline routing, not physical display appearance.

## Performance

The old `SYNTHETIC_HOST` baseline remains **14.405 FPS per stream**. It is not
directly comparable to Android-in-QEMU timings. In the final same-guest focused
workload, the initial sequential batch of six Type110/Type111 access units took
2.745 s (2.185 aggregate input FPS); per-call p50 was 122.6 ms Type110 and
89.7 ms Type111; p95 was 1.047 s and 1.008 s. The caller thread used 54 ms CPU
and the app process reported 5,297 KiB PSS. PSS excludes `mediaserver` and
other system processes. Output Surface submissions were 4 for the first pair
of streams and 2 after secondary recreation. Counts are not confirmed scanout
frames and this small sample is not a sustained throughput test.

Reducing the JNI wait to 100 ms and then 1 s failed the gate because Type110
had no decoded output before the shorter deadlines. The 5 s bounded wait is
retained for this emulated software-decoder path. This identified delayed
MediaCodec output as the observed bottleneck, but did not establish a
performance improvement. Hardware decoder selection on Honda remains
unverified.

## Readiness and acceptance gates

| Gate | State | Evidence/limit |
|---|---|---|
| G35-1 | PASS | Pinned AVD/image hashes; automated health verified boot, API, ABI, package manager, and display 1; owned emulator shut down. |
| G35-2 | PASS | Existing `ReceiverGeneration` setup/ingest executed the Java MediaCodec adapter through JNI. |
| G35-3 | PASS | Independent synthetic 32×32 Type110 and 64×64 Type111 decoding submitted output to separate Surfaces. |
| G35-4 | PARTIAL | Distinct logical IDs, Presentation Surface, decoder output submissions verified; independent overlay content readback/scanout is unproven. |
| G35-5 | PASS | Malformed Type111 closed only secondary; Type110 continued; Type111 recreated and submitted output. |
| G35-6 | PASS | Stale generation rejected; EOS and native/JNI ownership cleanup passed. Existing host suite includes 100 lifecycle cycles; the API17 MediaCodec test used one full cycle. |
| G35-7 | BLOCKED | Explicit decoder factory and stream data contract execute, but no authorized genuine receiver output provider/session handoff is available. Synthetic ingress is not a production source. |
| G35-8 | BLOCKED | `GENUINE_MEDIA_SOURCE_UNAVAILABLE`; no genuine Type111 media obtained, decoded, or displayed. |
| G35-9 | PARTIAL | API17 per-call throughput/latency/resource sample recorded. It is not comparable to the different-host 14.405 FPS baseline, and no improvement was established. |
| G35-10 | PARTIAL | Full repository suite (2,847 passed, 32 skipped, 65 subtests), source lock, staged public-safety check, focused native/Java/API17/emulator tests, and whitespace checks pass. Repository-health reports four inherited index/review-scope discrepancies; hosted checks and independent review are pending. |

```text
N0: Existing synthetic foundation; continued.
N1: Complete from prior independent genuine negotiation evidence.
N2: Complete for offline core and API17 integrated synthetic pipeline.
N3: Partial; strong VCM30T30 platform candidate, but no production session/media or cluster contract.
N4: Incomplete; supported Honda integration and independent recovery are not established.
N5: Incomplete; no genuine Honda-compatible Type111 execution.

M1: Complete (Campaign 34 exact model-specific source offer archived and classified).
M2: Strong platform compatibility candidate; not an exact reproducible firmware build.
M3: Complete for reproducible API17 ARM guest startup/health/shutdown.
M4: Complete for source-controlled injected decoder seam and API17 JNI adapter.
M5: Complete in the Android API17 ARM guest for synthetic access units.
M6: Incomplete; genuine dual-stream media source/provider unavailable.
M7: Incomplete; Honda authentication, receiver handoff, physical cluster, and recovery remain unverified.
```

`safeForHonda()` remains false. No installed receiver or library was modified.

## Verification

- `sh tools/build_r7b_host.sh` — PASS; receiver factory/failure/restart/EOS and existing 100-cycle host suite.
- `sh tools/test_r7c_java_api17.sh` — PASS; eight API17 Java adapter/policy suites.
- `ANDROID_NDK_HOME=.../23.2.8568313 sh tools/build_r7c_android_api17_armv7.sh` — PASS.
- `R7C2_ABI=armeabi-v7a sh tools/build_r7c2_test_apk.sh` — PASS; APK signature verification passed. Final APK SHA-256: `9b3eb0dde0f6891a8adcd81823b9c06fe7218034b9fb7551daeff6701199d9bc`.
- `python3 -m unittest tests.tools.test_legacy_api17_armv7_lab` — PASS, 3 checks.
- `python3 tools/legacy_api17_armv7_lab.py prepare`, `health`, and `stop` — PASS; existing AVD retained; overlay cleared; owned emulator stopped.
- API17 focused `integrated-mediacodec` — PASS with the receipt above.
- `PATH=/Volumes/ClarityLink\ USB\ Drive/ClarityLinkStudio/tool-cache/venvs/cl-t111-tests/bin:$PATH sh tools/run_tests.sh` — PASS; 2,847 passed, 32 skipped, 65 subtests; standard-library smoke (3) and simulator JavaScript checks passed.
- `python3 tools/honda-readonly-preflight/verify_comprehensive_source_lock.py docs/diagnostics/comprehensive-source-lock.json` — PASS; 33 pinned sources verified.
- `python3 tools/check_public_safety.py --staged --trusted-ref origin/codex/cl-jmcs-modernization-34` — PASS; all 16 staged files checked.
- `python3 tools/check_repo_health.py` — FAILS on inherited issues outside this diff: CL-R0 review-scope hash mismatch for `tools/build_cl_imp_03_apks.sh` and three reports missing from the index (`CL-T111-CAR-TEST-29-result.md`, `CL-T111-FRAMEWORK-25.md`, `CL-T111-ZERO-BUDGET-28-result.md`). The command also reports 0 broken curated links and 0 forbidden tracked extensions.
- `git diff --cached --check`, shell syntax checks, and `python3 -m unittest tests.tools.test_legacy_api17_armv7_lab` — PASS (3). Independent review and hosted PR checks remain pending.

## GitHub publication

- Branch: `codex/cl-t111-receiver-integration-35`, stacked on Campaign 34 branch `codex/cl-jmcs-modernization-34` at `a06d7d73babd143cb15aa0f070df61b89dce9ab6`.
- Implementation commit published: `fab88b706bf22a40cf04c10ce1d86bbe52b068b9`.
- Draft PR: [#189](https://github.com/bmreyes25/ClarityLink/pull/189), based on PR #188's head branch. At publication verification, remote branch SHA matched local SHA; the PR was open/draft with no review decision and no hosted checks reported. No independent review is claimed.
- PR #188 remains open with no independent reviews or hosted checks. No PR was merged.

## Remaining blockers and next action

1. **Genuine media provider:** there is no retained genuine access unit or
   authorized receiver output callback. A legitimate receiver/provider
   contract or authorized receiver environment is needed; no authentication
   workaround is appropriate.
2. **Honda integration:** the Type110 factory receiver is retained and the
   production authentication authority remains fail-closed. No compatible
   handoff to the independent receiver or Type111 stream is verified.
3. **Cluster delivery:** Android logical display 1 and Mitsubishi
   ExternalDisplay services do not prove a physical cluster frame contract,
   display crop/priority behavior, or recovery.
4. **Performance:** the API17 sample is small and QEMU/MediaCodec scheduling
   dominates. A same-environment comparison against the existing FFmpeg path
   or a legitimate target-equivalent hardware test is still needed.

**Single next engineering action:** establish a documented, authorized
receiver media-output provider that can hand ClarityLink complete H.264
access units with stream identity, generation, codec configuration,
timestamps, and EOS. The existing core now has a concrete API17 decode seam
waiting at that boundary.
