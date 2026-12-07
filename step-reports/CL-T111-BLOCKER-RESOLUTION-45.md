# CL-T111-BLOCKER-RESOLUTION-45 — blocker resolution

## Outcome

**Question →** Can the real Honda receiver object be safely extended into an accepted second display, and can an API 17 host-owned TextureView provide an appropriate decoder Surface?

**Method →** Reused Campaign 43/44 evidence, inspected the existing augmentation and Mitsubishi display sources, compared preserved API 17 framework classes with matching AOSP sources, and implemented/tested a lifecycle-safe host-supplied TextureView adapter. Reviewed the existing physical captures, HondaHack recovery documentation, and current manufacturer/repair resources without contacting a party or invoking recovery.

**Observation →** Campaign 43's receiver-created display dictionary is borrowed synchronously and remains primary-owned. The augmentation code accepts a locally modeled display array, but no Honda code path is known to consume it or provide secondary media authority. The original Android framework contains TextureView, SurfaceTexture, SurfaceView, and MediaCodec. API 17 instrumentation verified a TextureView Surface lifecycle on an isolated ARM emulator, including withdrawal, detach, and generation renewal. The Mitsubishi host's hardware acceleration and authorized insertion interface remain unknown. Existing decoder probe uses `releaseOutputBuffer(..., false)`, so it did not show playback. Saved geometry is not calibrated. HondaHack's USB recovery article is not proof of recovery when Android/init fails; exact-unit restoration remains unproven.

**Conclusion →** The TextureView adapter is an implemented and API 17 runtime-tested component for a caller that already owns an authorized hardware-accelerated View hierarchy. It does not establish Mitsubishi host admission, decoded video, physical scanout, warning priority, or a CarPlay media path. The secondary capability-object operation was not applied to the actual receiver object because no recovered receiver consumer accepts an added descriptor list; fabricating one would not test Honda acceptance. Production advertisement and Honda output remain fail-closed.

**Next action →** Obtain a documented authorized JMCS contract for a second stream and an authorized Mitsubishi content-host insertion contract. A separately reviewed and owner-approved, unchanged factory Navigation observation should pair a same-time Display 1 capture with a square-on physical cluster photograph. Independent restoration still requires an exact-unit procedure proven usable without Android/JMCS.

## Changes

- Added `TextureViewVideoOutput`, a host-supplied API 17 View adapter that owns its Surface wrapper, sends a synchronous loss callback before release, rejects stale generations, withdraws on texture destruction, and requires a fresh generation after reattachment. It refuses output in a software-rendered attached window.
- Added a separate permissionless TextureView API 17 instrumentation APK with a test-only hardware-accelerated Activity; the original component-free PaneLease APK remains unchanged in scope.
- Updated the PaneLease APK builder to select the installed Build Tools version instead of assuming absent `35.0.0`.
- Added detailed source-backed findings in [`research/native/cl-t111-blocker-resolution-45.md`](../research/native/cl-t111-blocker-resolution-45.md).

## Verification

- API 17 PaneLease and dedicated TextureView APK compile/package/sign: passed; both requested no permissions and build output remained on USB.
- API 17 ARM emulator dedicated TextureView lifecycle test: **1 passed**.
- API 17 ARM emulator component-free PaneLease suite: **7 passed**.
- `tests/jmcs/native/test_info_augmentation.py`, `test_info_augmentation_arm.py`, and `test_honda_setup_bridge.py`: **3 passed, 3 skipped**. These remain model/synthetic tests, not actual Honda capability-object construction.
- Configured `tools/run_tests.sh`: **2,858 passed, 34 skipped, 68 subtests passed**, self-locator 3/3, JavaScript checks passed, and `git diff --check` passed.
- `tools/check_source_discovery.py`: 0 ignored source files. `tools/check_repo_health.py` has six baseline failures reproduced on PR #199's base; none are introduced by Campaign 45.
- No decoded H.264 frame, visible pixel presentation, physical cluster output, Honda admission, or restoration procedure was tested.

## Status

`GENUINE_MEDIA_SOURCE_UNAVAILABLE` remains. `safeForHonda() == false`. No vehicle, receiver, firmware, factory warning, or authentication changes occurred. Independent technical review is pending; this PR must remain unmerged until required review and downstream contracts exist.
