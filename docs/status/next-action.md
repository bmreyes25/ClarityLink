# Next action — 2026-12-15

This file names the single active implementation task. The [master roadmap](../roadmap/claritylink-master-plan.md) is the only active project roadmap.

## CL-T111-DECODER-AB-01 — isolate the API 17 first-frame failure

**Accepted baseline:** fetched `origin/main` `c128322a7727df4dbe967f0e3983fbe596f1acea`; product-level Phase 1 acceptance remains 0/13. Do not advance a product version from this laboratory test.

**Question:** Does the existing API 17 decoder produce frames from the same 800×480 H.264 fixture when input is supplied as MediaExtractor format/CSD versus the current Annex-B/CSD adapter?

**Method:** Reuse the current decoder, JNI, Surface output, and API 17 lab. Hold fixture bytes, codec, dimensions, Surface, pacing, and run duration constant. Instrument input format/CSD, queued access units, decoder output buffers, EOS, and Surface frame callbacks. Run one bounded primary-only A/B, then stop on first reproducible difference or a confirmed zero-output result.

**Implementation and focused verification:** Add only the smallest decoder-lab instrumentation or adapter correction justified by source inspection. Add/update focused host/API 17 checks for format parsing, first keyframe, output-buffer accounting, EOS, and cleanup. Do not change the production decoder path unless the A/B isolates a concrete defect.

**Success criteria:** The report identifies which input path reaches output buffers and Surface callbacks using the identical fixture and codec, or establishes that both paths fail under the same measured conditions. Record exact fixture/source hashes, API 17 guest identity, frame counts, timing, and limitations. A pass is decoder evidence only; it does not prove Civic compatibility, Clarity hardware performance, Type111 delivery, or physical display output.

**Existing components:** `Api17SurfaceH264Decoder`, `Api17BufferH264Decoder`, `NativeBridge`, the existing primary fixture, and the current API 17 lab/build scripts. Do not add another media engine, general simulator, or receiver model.

**Stop conditions:** Stop if the environment cannot prove the guest/API/codec/fixture identity or if a valid secondary display is absent for later Presentation testing. Do not substitute a different codec, fixture, transport, or guest and call it an A/B.

**Next decision:** If output appears, continue to a bounded Presentation/reconnect/teardown run only on a guest with a verified second display. If both paths produce zero output, keep the display work separate and seek a specific decoder input defect supported by the logs before editing production code.
