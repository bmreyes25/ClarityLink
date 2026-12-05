# CL-JMCS-NATIVE-41 — native modification workflow findings

## Result

The preserved JMCS is not rebuildable from the available files: the USB corpus contains the original ARM executable, DWARF and symbol data, but not Mitsubishi source, headers, build files, or a link map. Narrow function and type information is recoverable. A new, independently authored API17/ARMv7 shared object was built from ClarityLink's existing C bridge sources and statically checked against the preserved Honda `libc.so` and `libdl.so` exports. This proves a small C module can be emitted for the receiver's Android-era ABI. It is not a JMCS patch, a discovered plugin, a functional receiver adapter, or an installable artifact.

`safeForHonda() == false`; production authentication and receiver behavior remain unchanged.

## Native evidence and build

The verified JMCS is ELF32 `ET_DYN`, ARM EABI5, with `/system/bin/linker`, and a SHA-256 matching the established artifact record. Its original compiler marker is GNU C 4.6.x-google (2012). DWARF statistics report 259 compilation units, 8,852 functions, and 28,537 typed parameters; useful names, prototypes, source line associations, and variable/type records survive. This is sufficient to reason about selected functions, not to reconstruct the complete source tree or reproduce the vendor build.

The NDK r23c Clang 12.0.9 API17 ARMv7 toolchain built the existing `setup_dispatch.c`, `honda_setup_bridge.c`, and `honda_cflite_adapter.c` into `libcl_jmcs_native_41_proof.so`. It is ELF32 `ET_DYN`, ARM EABI5, Thumb-2, soft-float procedure-call interface, with no text relocations or RPATH/RUNPATH. The output carries both SysV `DT_HASH` and `DT_REL` tables needed by the Android 4.2 linker, plus additional GNU hash/version metadata. Its SONAME dependencies are `libc.so` and `libdl.so`; its imported C runtime symbols were found in the preserved Honda libraries. The NDK artifact hash and full ELF report are retained in the USB private Campaign 41 build record.

The exported boundary is limited to the four bridge transaction functions. Inputs remain the existing opaque callback contract. In `honda_setup_bridge.h` the original-setup callback is explicitly a **model ABI**, not a cast to a recovered receiver function. Compilation therefore does not establish object-layout, ownership, callback, or entry-point compatibility.

The preserved DWARF gives `AirPlayReceiverSessionSetup` an opaque session, request dictionary, response-dictionary out pointer, and status return. Its name is not in JMCS's dynamic symbol table, although it appears in the full symbol/debug data. `ScreenRegister`, `ScreenCreate`, and `ScreenCopyMain` likewise are not established dynamic extension entry points. A few lower-level `ScreenStream` functions are dynamically exported, but they do not create/register a second screen or provide an authenticated Type111 SETUP, security, or session lifecycle. A preload cannot interpose an unexported setup function by name. Binary call-site patching or a vendor-source relink would still be required to connect a module to those receiver responsibilities.

The module has not been dynamically loaded on the target. The available API17 ARM AVD cannot start on the current host: Emulator 37 rejects its ARM guest under QEMU2; the preserved Emulator 30 classic package reports a missing ARM engine. An API17 x86 AVD cannot validate this ARM shared object. Static import resolution is evidence for loader compatibility, not runtime load evidence.

The Android 4.2 Bionic linker source accepts ARM ELF, requires SysV hash/REL relocation tables, and ignores unsupported dynamic tags; the receiver-era linker implementation is available from [AOSP Bionic android-4.2_r1](https://android.googlesource.com/platform/bionic/+/android-4.2_r1/linker/linker.cpp). The built module includes the required legacy tables. This is source-level compatibility analysis, not a runtime load test.

## Modification and loading decision

1. **Full JMCS source rebuild:** not presently reproducible. The missing proprietary source, headers, build graph, exact compiler command line, and vendor link inputs prevent a maintainable source relink. DWARF/decompiler output is not source recovery.
2. **Additive library:** technically compilable, but the stock receiver has no plugin registry. The recovered init service has no active `LD_PRELOAD`; a service-scoped `setenv` is syntactically supported, subject to the previously documented `AT_SECURE`/SELinux condition. Preloading alone still does not expose the unexported SETUP entry or supply the Type111 listener/security/lifecycle. A module loaded by init would be persistent boot configuration and would not solve those integration gaps.
3. **Modified executable:** remains the direct engineering direction because JMCS owns screen setup, session negotiation, and media routing. This campaign did not patch the preserved binary: a verified dispatch point, callable original-function trampoline, response/object ownership contract, and validated complete-image restoration procedure are still missing. The original installed copy remains untouched.

The next useful offline step is a narrowly scoped, private binary-rewrite prototype around one audited receiver SETUP call site, with byte-for-byte stock fallback and static ARM relocation/branch validation. It must first identify an executable code cave or a safe added load segment and preserve the original call path; it must not edit authentication. A host ARM instruction harness can validate the trampoline mechanics before any whole-JMCS modification is considered. This is separate from production readiness.

## Root and restoration boundary

The Mitsubishi FileManager is a USB file browser; the inspected APK/ODEX did not establish privileged system-write or recovery functions. The historical privileged route was SuperSU-family `/system/xbin/su` (2.77 marker), and earlier session evidence records `su -c id` returning root. That only proves root was available in that historical state. Static evidence shows logging, daemon, install, filesystem, and mount capabilities; a zero-persistent-write invocation was not proven. HondaHack's `su` runner also contains persistent system/startup operations and log deletion, so it is not a safe substitute for a restoration tool.

Original boot, recovery, NOR, startup, system/vendor, JMCS, and proxy copies are present on USB; recorded image pairs hash-match. No tested write-back, manufacturer restoration procedure for this exact receiver image, boot-independent recovery, or proven recovery after Android/JMCS failure is established. Honda's public reprogramming instructions restrict module reprogramming to an applicable service procedure/bulletin and warn of damage if interrupted; no matching receiver recovery procedure was found in the consulted material. See [Honda reprogramming guidance](https://techinfo.honda.com/rjanisis/pubs/web/RJAAI001_J2534.htm) and the [2018 Clarity owner's manual](https://owners.honda.com/utility/download?path=%2Fstatic%2Fpdfs%2F2018%2FClarity+Plug-In+Hybrid%2F2018_Clarity_PHEV_Media_Ports_%28USB%29.pdf). A hash-verified backup is not a restoration route.

## Display/rendering and receiver scope

Campaign 40 established the HondaHack pattern: Android-rendered content is inserted into Mitsubishi's external-display service hierarchy. It remains evidence of graphics reachability, not a supported video admission API. The ClarityLink MediaCodec can target a `Surface` only after a lifecycle owner supplies one. An independently managed `SurfaceView`/video Surface inside that hierarchy is a plausible implementation direction, but no supported factory Surface handoff, physical navigation crop/safe-area geometry, or warning-precedence contract is established. Do not claim visible cluster presentation.

Independent ClarityLink code can implement bounded secondary-stream state, decoder lifecycle, and Surface withdrawal once a legitimate receiver session provides authenticated stream identity, codec configuration, and owned frames. Existing setup/info C helpers remain opt-in offline contracts and are not Honda bindings. A hidden display flag or descriptor alone cannot implement missing stream negotiation/delivery. Production Type111 authorization remains fail-closed; no credential, protection, or Type110 path was changed.

## Experiment record

**Question →** Can an independently authored component be built for the exact receiver-era ARM/API environment and resolve only against preserved platform exports?

**Method →** Compile the existing bridge code with NDK r23c targeting API17/ARMv7; inspect ELF header, dynamic tags, relocation types, dynamic exports/imports, and compare imports against the preserved Honda `libc.so`/`libdl.so`.

**Observation →** The build and static symbol checks pass. The setup symbol is absent from the executable's dynamic symbol table; no plugin or safe restoration path is established. The stored ARM emulator did not start on this host.

**Conclusion →** Native component compilation for the receiver ABI is practical. Direct receiver integration, JMCS relinking/loading, runtime load, Honda display ownership, and restoration are not yet demonstrated.

**Next action →** In a private offline copy, audit one direct SETUP dispatch call site and prototype a branch/trampoline with exact stock fall-through. Require static relocation checks and an ARM harness; retain a fail-closed Type110-only fallback. No vehicle action is authorized.
