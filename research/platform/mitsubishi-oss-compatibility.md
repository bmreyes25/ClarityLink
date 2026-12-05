# Mitsubishi H_ADA_180560_00001 source compatibility

## QUESTION

Does the source served from Clarity's model-specific Mitsubishi OSS disclosure
provide a useful platform match for the archived Honda MY16ADA `.45` firmware,
and can its compatible multimedia components run in an API17 ARMv7 laboratory?

## METHOD

The official Mitsubishi disclosure URL embedded in the archived
`Group144/NR-000UH6TTBW-T/modelinf.xml` was accepted and downloaded through its
ordinary public source workflow. The response headers, source URL, acquisition
time, and hashes are retained privately under
`$STUDIO/research-private/Mitsubishi-OSS/`. The returned filename is
`168480_00001.tar.gz`; its decompressed TAR SHA-256 matches the separately
preserved `168480_00001.tar`. Outer and nested archives were inventoried before
selective inspection. Vendor source and firmware remain outside public Git.

The kernel ZIP was inspected for VCM30T30 board/configuration and multimedia
interfaces. The `mcservice_lib.zip` contents were correlated with the archived
`.45` package inventory, native dependency metadata, and `jmcs` strings. A
classic Android ARM emulator from Google's archived macOS distribution was
isolated on the ClarityLink USB drive. A manually defined AVD avoided
`devices.xml`/avdmanager dependencies. After correcting the AVD data partition
size to match the image, it booted the existing API17 ARM system image. Test
APK and native library artifacts were installed/executed only in that guest.

## OBSERVATION

### Source provenance and compatibility

The exact model-specific disclosure endpoint
`http://www.embedded-carmultimedia.jp/linux/oss/download/H_ADA_180560_00001`
returned `168480_00001.tar.gz` as an HTTP attachment. This is affirmative
provenance for the archive being offered for the Clarity disclosure; the
different numeric archive identifier alone is not evidence of a wrong
download. The tar and gzip hashes, response headers, archive inventory, and
component hashes are recorded in the private source manifest. This does not
establish that Mitsubishi used byte-identical source releases for every
MY16ADA variant.

The archive contains Linux 3.1.10 source, `arch/arm/mach-tegra/board-vcm30t30.c`
and related VCM30T30 board files, plus
`arch/arm/configs/tegra_vcm30t30_android_defconfig`. The defconfig enables
`CONFIG_MACH_VCM30T30`, Tegra3, Mitsubishi configuration, NVAVP, framebuffer,
Tegra display controller, and the ADV7181D/HDMI receiver drivers. Archived
`.45` identity is `Honda/Andromeda/vcm30t30a:4.2.2/1.F1A2.45/21`; archived
modules report Linux 3.1.10 vermagic. This is strong model/platform source
compatibility evidence, not an exact reproducible `.45` kernel build: the
precise final config, vendor patch delta, compiler, and binary correspondence
are not established.

### Multimedia source and application contracts

`mcservice_lib.zip` contains a systemd V208-derived libudev implementation and
Libav `libavresample` 1.1.0 source; it does not contain the proprietary Android
`framework.mcservice` package or `jmcs`. The archived `jmcs` has a
`libudev.so` dependency and Libav 10.5/libavresample strings. The archived
`libavresample.so.1` is versioned 1.1.0. This is useful source/version
correlation, but not proof that the disclosed sources reproduce the exact
installed shared objects. `libavresample` is audio resampling and does not
address the H.264 video bottleneck.

The vendor libudev component was cross-built for Android API17 ARMv7 with
VFPv3-D16 baseline flags. In the API17 ARM guest it completed `udev_new`,
enumerator creation, match setup, and device scan (`scan=0`). The generic
Cortex-A8 virtual CPU cannot execute NEON; a first attempted NEON artifact
raised SIGILL in `udev_list_init`. Re-running with the VFPv3-only artifact
passed. The working library SHA-256 and guest receipt are retained privately.

The archived `.45` media codec configuration advertises NVIDIA H.264 OMX
decoders and the image contains NVIDIA OMX, Stagefright, EGL, GLES, and
multimedia libraries. Android's application-level `MediaCodec` to `Surface`
path is therefore a legitimate ClarityLink candidate. Tegra `nvhost`, `nvmap`,
`nvavp`, and display-controller drivers are kernel interfaces, not a supported
application API; no direct private ioctl use is proposed. The target's actual
decoder selection and hardware acceleration have not been measured.

### Recovered API17 ARM lab

The public June 2026 Apple Silicon report motivated testing Google's archived
emulator package. The downloaded package identifies itself as Emulator
30.2.2.0 (build 6885378), rather than the report's stated 30.0.26. Its classic
ARM guest backend ran under Rosetta. A manually constructed USB-resident AVD
booted the existing `google_apis/armeabi-v7a` API17 image with
`sys.boot_completed=1`, Android 4.2.2, SDK 17, ABI `armeabi-v7a`, and framework
services including ActivityManager, PackageManager, WindowManager,
MediaPlayer, and SurfaceFlinger. SwiftShader plus an Android overlay exposed
logical display IDs 0 and 1. A separate NDK API17 ARM native executable also
ran in the guest.

The API17 lab APK executed its `MediaCodec` H.264 adapter on two independent
surfaces. It submitted one frame for each of the synthetic primary and
secondary fixtures, reset the secondary decoder from 32x32 to 64x64 and
submitted a frame, and rejected a stale stream generation. The receipt states
`surfaceSubmissionOnly=true`, `syntheticFixtures=true`, and
`physicalScanout=UNPROVEN`. Per-operation elapsed times were 3.63s, 3.25s, and
3.50s on this highly emulated ARM guest. These tiny-fixture timings are not a
steady-state video benchmark and cannot be compared to the prior 14.405 FPS
per-stream host baseline or extrapolated to Tegra hardware.

## CONCLUSION

The source classification is `STRONG_COMPATIBILITY_CANDIDATE` for the
MY16ADA/VCM30T30 platform. The source plus archived image evidence recovers a
real API17 ARM execution path and permits execution of API17 MediaCodec,
Surface, and vendor-source-derived ARM code. This resolves the prior general
API17 ARM execution blocker for isolated application/native tests. It does not
recreate the Honda-specific Android services or prove a factory-compatible
receiver contract.

The source-controlled dual-stream receiver core remains the viable development
architecture. A factory additive route still lacks a proven authenticated
session/frame handoff, and no independent production authentication authority
is available. MediaCodec-to-Surface is a concrete platform adapter direction,
but the current runtime probe is not connected to a genuine CarPlay transport
or the receiver core. Type110 preservation and physical cluster delivery
remain unproven on Honda.

Related Honda research confirms substantial generation and regional variation:
MY16ADA/Andromeda reports are useful comparison evidence, while other Civic,
Accord, CR-V, Acura, and Honda Connect systems must not be treated as ABI
compatible without matching model, hardware, firmware, and package evidence.
The European 2015 Honda Connect Tegra 3/Android 4.0.4 report is a distinct
regional system, not a Clarity implementation source.

## NEXT ACTION

Wire the API17 MediaCodec Surface adapter behind the existing receiver's
decoder/display interfaces in the isolated lab, preserving explicit
authentication-provider and stream-generation boundaries. Then test it with
retained genuine Type111 media if that media is legitimately available; the
current fixture test is synthetic. On a future compatible target, measure the
actual selected codec, sustained FPS, drops, and latency before claiming a
hardware-acceleration benefit. Keep N4/N5 and deployment gates closed until
legitimate authentication, factory-compatible integration, independent
recovery, and Honda runtime evidence exist.

## External references (deduplicated)

- [Model-specific Mitsubishi disclosure](http://www.embedded-carmultimedia.jp/linux/oss/download/H_ADA_180560_00001) — official source offer; HTTP response mapped this model endpoint to the archive above.
- [June 2026 ARMv7 emulator report](https://github.com/JuanFunkin/BattleShipDX/blob/main/docs/android_armeabi_v7a_2026-06-20.md) and [Google emulator build 6885378](https://dl.google.com/android/repository/emulator-darwin-6885378.zip) — legacy classic ARM guest workaround; locally verified on API17.
- [PANDA Android notes](https://github.com/panda-re/panda/blob/dev/panda/docs/Android.md) and [AOSP classic emulator documentation](https://android.googlesource.com/platform/external/qemu/+/emu-master-dev/android/docs/DEVELOPMENT.md) — legacy Goldfish alternatives; not needed after native macOS ARM guest recovery.
- [Android media architecture](https://source.android.com/docs/core/media) — Stagefright/codec integration context; the target's `.45` codec XML is stronger target-specific evidence.
- [InsideEVs MY16ADA/Clarity thread](https://www.insideevsforum.com/community/threads/infotainment-specifications-just-for-giggles-and-grins-the-tablet-way-tech-post.8495/) and [CivicX infotainment update thread](https://www.civicx.com/forum/threads/infotainment-software-update.16505/page-8) — community evidence of model/firmware variation, not source provenance.
- [Honda Connect Tegra 3 regional report](https://car.watch.impress.co.jp/docs/news/669567.html) — 2014 report about 2015 European Civic/Civic Tourer/CR-V with Android 4.0.4; explicitly not evidence of Clarity ABI compatibility.

## Evidence classification

| Milestone | State | Evidence |
|---|---|---|
| M1 vendor source acquired/classified | Complete | Exact model-specific HTTP provenance and private hashes; strong compatibility candidate |
| M2 target platform source compatibility | Strong candidate | VCM30T30 board and Android defconfig + archived `.45` identity/vermagic; exact build unresolved |
| M3 native development environment reproducible | Partial | API17 ARM NDK build and classic AVD run on USB; AVD setup was manually constructed and is not yet a one-command bootstrap |
| M4 source-controlled modernization component | In progress | Existing independent dual-display receiver core; API17 MediaCodec Surface probe persisted in lab APK |
| M5 component executes in compatible lab | Complete for probe | API17 ARM guest, libudev scan, dual-surface MediaCodec probe and stale-generation rejection |
| M6 genuine dual-stream laboratory integration | Incomplete | Genuine negotiation exists from Step 43P, but no genuine media is wired into this receiver/runtime |
| M7 verified Honda integration prerequisites | Incomplete | Honda auth/session/frame/display contract and independent recovery remain unresolved |

| Readiness | State |
|---|---|
| N0 | Existing offline synthetic foundation |
| N1 | Complete from prior Step 43P genuine independent negotiation evidence |
| N2 | Complete for existing offline verification; this API17 probe adds runtime evidence |
| N3 | Partial; platform source compatibility is stronger, but Honda ABI/runtime contract is not verified |
| N4 | Incomplete; no supported integration plus independently verified recovery |
| N5 | Incomplete; no genuine Type111 through a Honda-compatible receiver path |
