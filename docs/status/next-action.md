# Next action — 2026-12-15

This file names the single active implementation task. The [master roadmap](../roadmap/claritylink-master-plan.md) is the only active project roadmap.

## CL-T111-NAV-APP-01 — build the navigation-only API 17 application

**Accepted baseline:** fetched `origin/main` `d39af94904c453bc1588c3fd059bab973392b174`, including hardware-first roadmap PR #220. Issue #219 is In Progress. Product-level Phase 1 acceptance remains 0/13. `safeForHonda()` remains false.

**Question:** Can the existing ClarityLink media/display engine produce one independently buildable, navigation-only API 17 / ARMv7 app candidate with configurable Civic-derived laboratory geometry?

**Method:** Inspect and reuse the current shared engine and Android application modules. Remove music overlay/menu/tracker and popup-suppression requirements from the navigation app path; do not add a second media engine or import CivicAltScreen source pending redistribution review. Use a configurable lab profile of 800×480, 584×192 navigation region at y=20, target 60 FPS. Keep the authorized receiver-media interface out of scope and report it as an external integration boundary.

**Implementation and verification:** PR #223 adds a standalone `NavigationDisplayProfile` value object with the 584×192/y=20 default and includes it in the API 17 package. It does not yet provide an independent navigation activity; the current disabled candidate still uses the lab app source set. Focused regressions passed (19 tests), and the full offline suite passed (2,779 tests, 32 skipped, 65 subtests, plus configured smoke and JavaScript checks). The API 17 disabled-candidate APK built with build-tools 36.1.0 and SHA-256 `cd81d842e207f168e479a850799917a973f92365db0af0fb9e5f3f3d025fea03`. No emulator was started. The APK remains disabled and uninstalled; no runtime or vehicle qualification is claimed.

**Remaining success criteria:** Create a buildable navigation-only API 17 / ARMv7 activity and package source set that excludes lab fixture UI/assets, reuses the existing shared renderer/media components, preserves configurable provisional geometry, and excludes music UI. Keep deployment disabled and `safeForHonda()` false. This task does not establish NVIDIA decode performance, physical presentation, Type111 delivery, warning priority, recovery, or vehicle compatibility.

**Existing components:** Current `android/cl-imp-03-app`, `src/claritylink-renderer/android-api17`, JNI/native decoder, and the shared Type111 media provider. Reconcile reuse before modifying code. Do not create a second app/engine, generic receiver model, QEMU target, or simulator.

**Hardware qualification requirements after the build:** Representative Honda-generation Tegra hardware with the actual API 17 MediaCodec stack; a physically connected secondary display; bounded H.264 test streams including concurrent decoding; CPU, RAM, frame timing, and temperature telemetry; repeated app start/stop, surface loss/reconnect, process cleanup; and documented factory-display/recovery assessment. This is a separate bench task and is not authorized by the build task.

**Next decision:** Implement the independent navigation-only Activity/package path using reviewed existing components; do not run a simulator or add simulation dependencies. Then identify or acquire access to a representative hardware bench for measured qualification. Keep the authorized receiver-media interface, physical Clarity geometry/warning priority, factory continuity, and independent restoration as separate blockers. Do not reopen emulator A/B, QEMU, or Phase 2 work.
