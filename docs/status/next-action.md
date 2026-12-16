# Next action — 2026-12-15

This file names the single active implementation task. The [master roadmap](../roadmap/claritylink-master-plan.md) is the only active project roadmap.

## CL-T111-HW-BENCH-01 — qualify the navigation candidate on representative hardware

**Current software checkpoint:** Independent API 17 navigation activity and standalone candidate package are implemented in open [PR #224](https://github.com/bmreyes25/ClarityLink/pull/224), stacked on open, unmerged PR #223. The package reuses the existing API 17 Surface H.264 decoder and configurable 800×480 / 584×192 / x=0 / y=20 / 60 FPS profile. It contains no receiver acquisition, simulator, fixture UI/assets, music UI, native library, or permissions. The app and activity remain disabled; `safeForHonda()` remains false.

**Offline evidence:** An independently generated FFmpeg Annex-B stream supplied SPS/PPS and eight access units. The bounded queue/gate passed 17 focused assertions for initial IDR synchronization, P-frame rejection, bounded GOP and overflow recovery, monotonic timestamps, stale generations, surface reset, reconnect fencing, and cleanup. The standalone API 17 APK built and its manifest, DEX contents, permissions, and dependencies were inspected. The full offline suite passed 2,781 tests, with 33 skipped and 65 subtests passing. These results do not demonstrate Android MediaCodec decoding or hardware presentation.

**Next question:** Does the candidate start, sustain and withdraw navigation video through the real API 17 NVIDIA MediaCodec and a representative secondary-display Surface while factory display behavior is observable?

**Required bench and measurements:** Obtain a Honda-generation Tegra head-unit/display bench with known hardware identity and no vehicle installation. Measure H.264 startup from SPS/PPS and clean IDR; frame timing and stalls; concurrent decode and backpressure; CPU, RAM and temperature; Presentation geometry and surface lifecycle; repeated app start/stop and disconnect/reconnect; codec/surface/thread cleanup; and factory-display restoration behavior. Keep the session offline and bench-only. Do not write to receiver or firmware state, alter warnings or controls, or connect the candidate to a vehicle.

**Blocked inputs:** No representative bench or target hardware run has been demonstrated in this session. The authorized iPhone-origin Type111 media provider remains a separate unresolved integration boundary. Clarity physical navigation aperture, warning priority, complete factory restoration, and vehicle qualification remain unverified. Phase 1 acceptance remains 0/13.

**Method boundary:** Do not restart receiver campaigns, emulator decoder experiments, QEMU, or simulator qualification. Continue only with hardware-relevant measurements and implementation fixes against observed hardware results. Keep the receiver-media interface isolated. No vehicle deployment.
