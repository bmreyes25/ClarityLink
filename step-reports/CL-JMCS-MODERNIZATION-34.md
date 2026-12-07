# CL-JMCS-MODERNIZATION-34 — Campaign closeout

## Executive summary

**QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION**

Can ClarityLink move from receiver reverse engineering toward independently
controlled receiver functionality using the newly acquired Mitsubishi source?
We correlated the public model-specific source response with archived `.45`
firmware, reconstructed an isolated API17 ARM guest, and ran vendor-derived
native code and the existing API17 dual-Surface H.264 adapter. The source is a
strong VCM30T30 platform compatibility candidate, and the old API17 ARM runtime
blocker is cleared for isolated lab execution. The receiver modernization is
still laboratory-only: no Honda-compatible authenticated-session handoff,
authorized production authentication provider, genuine media playback, or
physical cluster contract has been established. Next, connect the API17
MediaCodec Surface adapter to the source-controlled receiver's decoder/output
interfaces, then validate it with legitimately available genuine Type111
media.

## Source acquisition and findings

Mitsubishi's exact model-specific disclosure URL in the archived Clarity model
configuration returned an HTTP attachment named `168480_00001.tar.gz`. The
compressed download was 126,437,472 bytes (SHA-256
`2b4a41f9b5828ab7f46fecaaaf0876dc90543ee6c78f1bcbb48857849d8f8de5`); its
decompressed TAR matches the independently acquired `168480_00001.tar` SHA-256
`4f68d14f3c2e9d6442c11a279332d6a48eb9834cfcb4f98a93cf82d78fdfdfd1`.
Response headers, model-specific URL, acquisition date, archive inventory,
component hashes, and firmware correlations are preserved privately under
`$STUDIO/research-private/Mitsubishi-OSS/`. The different numeric archive name
does not negate the official response provenance. It also does not prove
Mitsubishi reused identical source for every MY16ADA variant.

The source contains Linux 3.1.10, `board-vcm30t30.c` and related board files,
and `tegra_vcm30t30_android_defconfig` with VCM30T30, Tegra3, Mitsubishi,
NVAVP, framebuffer, display-controller, and relevant video/HDMI driver
configuration. Archived `.45` identifies as
`Honda/Andromeda/vcm30t30a:4.2.2/1.F1A2.45/21`; archived modules identify
Linux 3.1.10 vermagic. Classification is
`STRONG_COMPATIBILITY_CANDIDATE`, not `EXACT_SOURCE_MATCH`: exact final config,
vendor patch delta, compiler, and reproducible image correspondence remain
unknown.

`mcservice_lib.zip` contains systemd V208-derived libudev and Libav
libavresample 1.1.0; it does not contain the proprietary Android
`framework.mcservice` or `jmcs`. Archived `jmcs` depends on `libudev.so` and
has Libav 10.5/libavresample strings; archived `libavresample.so.1` reports
1.1.0. This is meaningful version/source correlation, not a proven byte-level
build match. Resampling is audio-only and does not improve video decoding.

The private archive inventory and compatibility analysis are summarized in
[the platform source report](../research/platform/mitsubishi-oss-compatibility.md).
No vendor archive, proprietary binary, raw vehicle evidence, or private source
manifest was added to Git.

## Architecture and implementation

Continue with the independently authored, source-controlled dual-stream
receiver core as the development architecture. Its primary/secondary stream
identity, ownership, separate lifecycle, failure isolation, and explicit
authentication-authority interface are reusable. The lab-only synthetic
authority remains test-only. The additive factory route is not implementable
on current evidence because no authenticated session/frame handoff is verified.
Component replacement is not a Honda deployment path during this campaign.

This campaign's source changes:

- `tools/mitsubishi_oss_inventory.py` and
  `tests/tools/test_mitsubishi_oss_inventory.py` provide reproducible, safe
  archive inventory and validation.
- `tools/build_mitsubishi_libudev_armv7_api17.sh` cross-builds the disclosed
  libudev sources for Android API17 ARMv7, using a VFPv3-D16 baseline. A
  NEON-enabled build SIGILLed under the virtual Cortex-A8; using the portable
  VFPv3 artifact resolved that guest instruction mismatch.
- `android/cl-imp-03-app/java/org/claritylink/android/Api17DecoderLabActivity.java`
  persists a private pass/fail receipt with elapsed time for its existing
  independent-surface, resolution-reset, and stale-generation checks. This
  makes results retrievable even when the API17 emulator has no usable logcat
  device.

## Laboratory results

| Evidence class | Result |
|---|---|
| `SYNTHETIC_HOST` | Existing receiver core and prior dual-stream tests remain the host baseline; current focused tests are listed below. |
| `NATIVE_ARM_LAB` | API17 ARMv7 NDK native hello executed. Vendor-derived libudev completed `udev_new`, enumeration allocation, match setup, and scan (`scan=0`) in the guest. |
| `ANDROID_API17_LAB` | Android 4.2.2, SDK 17, `armeabi-v7a`, `sys.boot_completed=1`; framework services loaded. Manually authored AVD metadata bypassed `devices.xml`. SwiftShader overlay produced logical displays 0 and 1. |
| `ANDROID_API17_LAB` | Existing API17 `MediaCodec` adapter submitted synthetic Type110 and Type111 H.264 frames to distinct Surfaces, reset Type111 from 32x32 to 64x64, and rejected an old generation. Receipt: `CLIMP08_API17_MEDIACODEC_PASS`, with `surfaceSubmissionOnly=true` and `physicalScanout=UNPROVEN`. |
| `GENUINE_IPHONE_LAB` | No new experiment repeated Step 43P. No genuine Type111 media was obtained, decoded, or independently displayed in this runtime. |
| `HONDA_STATIC_ANALYSIS` | Strong Mitsubishi platform source candidate and `.45` multimedia metadata correlation; exact binary/build and OEM application ABI remain incomplete. |
| `HONDA_RUNTIME` | Not performed; no vehicle connection or modification in this campaign. |

The classic emulator archive used the macOS package for build ID 6885378. Its
actual binary reported Emulator 30.2.2.0, despite the motivating report's
30.0.26 label. A first API17 boot failed because the AVD's configured data
partition did not match the image geometry; correcting it to 2 GiB booted.
PANDA's legacy Goldfish route was not pursued after successful API17 ARM guest
execution.

## Performance

The previous `43t1-r7d` synthetic host baseline remains **14.405 FPS per
stream** over 30 minutes. It is unchanged and is not comparable to this new
small guest test. In the API17 ARM emulator, two-frame feed batches took
approximately 3.63 seconds (primary), 3.25 seconds (secondary), and 3.50
seconds (secondary resolution reset); each batch submitted one decoded frame
in the adapter's synchronous test contract. The test runs under ARM emulation
and virtual graphics, with 32x32/64x64 synthetic clips. It is not a sustained
FPS/latency benchmark, and hardware acceleration is unconfirmed. No performance
improvement is claimed. The newly executable MediaCodec-to-Surface route
removes the software color-conversion and full-frame copy stages if integrated
with a compatible authenticated receiver path, but that benefit still needs a
comparable workload measurement.

## External research impact

The June 2026 report supplied a viable legacy ARM emulator lead; direct
execution showed the archive's actual version/build and proved API17 ARM guest
execution on this Mac. AOSP media architecture and the archived `.45` codec
configuration support using public Android `MediaCodec`/`Surface` APIs for an
independent component. Kernel Tegra interfaces (`nvhost`, `nvmap`, `nvavp`)
remain kernel-level evidence, not an app-level contract. Related Honda/Acura
community reports show changing platform, region, and firmware combinations;
they were used only to prevent overgeneralization, not to infer compatibility.
The full deduplicated source list and applicability notes are in the platform
report.

## Readiness

| Milestone | State |
|---|---|
| N0 | Existing synthetic native foundation. |
| N1 | Complete from earlier genuine independent Step 43P negotiation. |
| N2 | Existing offline integration plus this API17 ARM runtime check. |
| N3 | Partial; source/platform compatibility strengthened, Honda-specific contract unverified. |
| N4 | Incomplete; supported integration and independent recovery are not established. |
| N5 | Incomplete; no genuine Type111 through a Honda-compatible receiver path. |
| M1 | Complete; model-specific source offer acquired, hashed, and classified. |
| M2 | Strong candidate; VCM30T30 board/defconfig and firmware Linux identity correlate; exact build unresolved. |
| M3 | Partial; API17 ARMv7 guest and tested components work, but AVD creation/repair is still manual rather than a reusable one-command bootstrap. |
| M4 | In progress; source-controlled core exists and API17 MediaCodec surface adapter executes, but integration remains a lab probe. |
| M5 | Complete for libudev and API17 media probe. |
| M6 | Incomplete; genuine negotiation evidence exists separately, but genuine media is not integrated here. |
| M7 | Incomplete; authentication/session/frame and cluster contracts plus independent recovery remain unresolved. |

`safeForHonda()` and deployment readiness remain fail-closed. Factory Type110
preservation, legitimate production authentication, physical cluster
compatibility, and recovery are non-negotiable and unverified.

## GitHub and verification

Working branch: `codex/cl-jmcs-modernization-34`; starting head was
`137b4e5639796aa98da15f9b3d9288d5d1e5a03d`. The worktree reservation is
registered to this path and scoped files were extended to include the runtime
receipt change. `origin` is canonical, but this branch has no remote ref or
upstream. PR #186 remains open on the parent campaign branch
`codex/cl-t111-honda-negotiation-21`, based on `codex/cl-t111-honda-negotiation-20`;
it is not this campaign's PR. The automatic task preflight was unavailable.
Publication uses the repository's explicit-scope checkpoint flow, which
validates the canonical remote, open stacked base, public-safe files, test
command, and remote/PR readback. The final remote commit and PR state are
recorded after that flow completes.

The API17 APK rebuilt successfully; its display-lab APK SHA-256 is
`7978dd9e39921cf32689be0b5fe4e0c03b9f57be4dcfc933f162ae2e6597bf3c`. It was
installed and run only in the isolated emulator. The private receipt hashes
and working libudev hash are recorded on the USB drive. Focused verification
on the final source state passed: 60 tests across the vendor archive inventory,
receiver lab, and integrated dual-receiver suites; `sh -n` for the libudev
build script; and `git diff --check`. The canonical `tools/run_tests.sh`
completed with 2,843 passed, 33 skipped, and 65 subtests passed; its three
self-locator smoke checks and simulator JavaScript checks also passed. The
source-discovery check returned `IGNORED_SOURCE_COUNT 0`. The repository health
check failed on pre-existing consistency issues: a stale CL-R0 review-scope
hash for `tools/build_cl_imp_03_apks.sh` and three older reports absent from
the report index. Those unrelated records were not altered. The isolated
emulator overlay was cleared and the emulator was shut down normally.

## Remaining blockers and next action

1. **Production authentication / Honda receiver integration:** no authorized
   provider or documented stock session-to-secondary-stream handoff is
   available. This needs legitimate external authority or a documented
   compatible interface; bypassing authentication is not an option.
2. **Genuine Type111 media in this receiver:** prior Step 43P negotiation does
   not provide retained playable media. A new authorized receiver environment
   or a lawful retained test stream is required; this does not require another
   unchanged negotiation run.
3. **Honda physical display and recovery:** the external logical display and
   Nippon Seiki disclosures do not identify a safe physical cluster frame
   contract or independent recovery path. No live vehicle test is justified.
4. **Performance:** QEMU timing is dominated by the emulated guest and tiny
   workload. A comparable sustained workload on real Tegra or an equivalent
   hardware lab is required before claiming target throughput.

**Single next engineering action:** wire the already executing API17
MediaCodec/Surface adapter into the existing receiver's decoder/output seam in
the isolated runtime, maintaining stream isolation and explicit auth
boundaries. This closes the current gap between a working receiver core and a
separately working Android media adapter without claiming Honda integration.
