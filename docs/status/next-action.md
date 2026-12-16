# Next action — 2026-12-15

This file names the single active implementation task. The [master roadmap](../roadmap/claritylink-master-plan.md) is the only active project roadmap.

## CL-T111-NAV-APP-01 — build the navigation-only API 17 application

**Accepted baseline:** navigation-only documentation checkpoint for issue #219, stacked on `integration/civicaltscreen` / PR #218. Product-level Phase 1 acceptance remains 0/13. `safeForHonda()` remains false.

**Question:** Can the existing ClarityLink media/display engine produce one independently buildable, navigation-only API 17 / ARMv7 app candidate with configurable Civic-derived laboratory geometry?

**Method:** Inspect and reuse the current shared engine and Android application modules. Remove music overlay/menu/tracker and popup-suppression requirements from the navigation app path; do not add a second media engine or import CivicAltScreen source pending redistribution review. Use a configurable lab profile of 800×480, 584×192 navigation region at y=20, target 60 FPS. Keep the authorized receiver-media interface out of scope and report it as an external integration boundary.

**Implementation and focused verification:** Produce an API 17 / ARMv7 build artifact in the local build output; add or update focused offline contract checks for navigation-only configuration, geometry, surface lifecycle, stream withdrawal, and resource ownership. Verify build metadata/ABI. Do not make emulator decoding or synthetic frames the acceptance target. Preserve existing simulator code/tests/evidence without running new simulator qualification campaigns.

**Success criteria:** One repeatable build targets API 17 / ARMv7, uses the existing engine, exposes the configurable provisional navigation region, and contains no required music UI behavior. Focused offline checks pass for relevant contracts. Report exact source/build identifiers and clearly state that this does not establish NVIDIA decode performance, physical presentation, Type111 delivery, or vehicle compatibility.

**Existing components:** Current `android/cl-imp-03-app`, `src/claritylink-renderer/android-api17`, JNI/native decoder, and the shared Type111 media provider. Reconcile reuse before modifying code. Do not create a second app/engine, generic receiver model, QEMU target, or simulator.

**Hardware qualification requirements after the build:** Representative Honda-generation Tegra hardware with the actual API 17 MediaCodec stack; a physically connected secondary display; bounded H.264 test streams including concurrent decoding; CPU, RAM, frame timing, and temperature telemetry; repeated app start/stop, surface loss/reconnect, process cleanup; and documented factory-display/recovery assessment. This is a separate bench task and is not authorized by the build task.

**Next decision:** If the app builds and focused contracts pass, identify or acquire access to a representative hardware bench and scope a measured qualification. Keep receiver-media authorization, physical Clarity geometry/warning priority, factory continuity, and independent restoration as separate blockers. Do not reopen emulator A/B, QEMU, or Phase 2 work.
