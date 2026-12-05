# CL-JMCS-NATIVE-41 — native receiver modification workflow

## Question → method → observation → conclusion → next action

**Question →** Can ClarityLink build a native module for the original Honda JMCS ABI, and what still prevents that module from extending the actual receiver?

**Method →** Verified the USB worktree and reservation; inspected the preserved JMCS ELF, DWARF, dynamic symbol table, `ScreenStream` exports, the existing ClarityLink C SETUP bridge, and prior init/root/recovery records. Built the existing bridge with the USB NDK r23c for API17/ARMv7. Compared its dependencies and imported symbols with the preserved Honda `libc.so` and `libdl.so`; ran focused and full repository tests. No vehicle or ADB connection was used.

**Observation →** JMCS is an ARM EABI5 `ET_DYN` executable compiled with a GNU C 4.6.x marker. Its debug data contains 259 compilation units, 8,852 functions, and 28,537 typed parameters, but the source tree/build files/headers/link map are not present. The real `AirPlayReceiverSessionSetup` function is described by DWARF and the full symbol table but is absent from `.dynsym`; `ScreenRegister`, `ScreenCreate`, and `ScreenCopyMain` are not established dynamic loader entry points either. Lower-level `ScreenStreamStart/Stop/ProcessData` are exported, but do not provide a second-screen creation, authenticated Type111 setup, or stream ownership contract.

The new `libcl_jmcs_native_41_proof.so` is an API17 ARMv7/Thumb2 ELF32 EABI5 shared object. It uses only `libc.so`/`libdl.so`, and each imported C symbol exists in the preserved Honda libraries. It contains legacy SysV `DT_HASH` and ARM `DT_REL` records, no `DT_RELA`, text relocations, RPATH, or RUNPATH, and exposes only four bridge transaction entry points. The exact build and caveats are in [`research/native/cl-jmcs-native-41.md`](../research/native/cl-jmcs-native-41.md). This is a toolchain/ELF compatibility artifact; its callback ABI is explicitly modeled and is not bound to JMCS.

The API17 ARM emulator did not start on this host. Emulator 37 reported `CPU Architecture 'arm' is not supported by the QEMU2 emulator`; the preserved Emulator 30 classic binary reported `Missing emulator engine program for 'arm' CPU`. The produced module was not dynamically loaded. Static import checks do not prove the old linker loaded it.

The recovered JMCS init service has no current `LD_PRELOAD`. A service-scoped `setenv` is supported by the archived init, subject to the recorded SELinux/`AT_SECURE` uncertainty, but loading a library would not interpose the unexported SETUP function or add a Type111 stream lifecycle. A private executable modification is the direct direction; it has not yet been patched because an audited call-site trampoline, original-call fallback, precise response/object ownership, and a validated restoration route are missing.

Earlier records establish an archived SuperSU-family `su` path and historical root command success. They do not establish a safe zero-write elevated tool: the binary includes logging/daemon/install/mount capabilities and HondaHack's root workflow contains persistent startup edits. The Mitsubishi FileManager remains an ordinary USB browser. Original boot, recovery, NOR, startup, system/vendor, JMCS and proxy copies are present and hash-consistent, but no restoration simulation, boot-independent recovery, or exact-unit manufacturer restore procedure has been verified.

HondaHack's external-display injection remains evidence of Android graphics reachability. A MediaCodec `Surface` within that hierarchy is plausible, but no supported video Surface handoff, physical navigation crop/safe area, or warning-priority contract is established. No genuine media, authentication, Type110 path, or vehicle code was changed.

**Conclusion →** A small independently authored ARM/API17 C component can be built with a limited dependency surface compatible by static evidence with the receiver's preserved Bionic libraries. Source-level JMCS rebuild is not available from this corpus. A preload/module alone is insufficient; direct receiver integration still requires executable call-site modification or vendor source, and recovery remains unproven. `GENUINE_MEDIA_SOURCE_UNAVAILABLE`; `safeForHonda() == false`.

**Next action →** In an isolated private copy, audit one exact SETUP dispatch call site and prototype a bounded ARM branch/trampoline with the original Type110 path as exact fall-through. Validate relocation/branch ranges and saved-register behavior in a focused ARM harness before modifying a whole JMCS copy. Preserve stock bytes and authentication. No physical test is authorized.

## Verification

Tested source base: Campaign 40 commit `1f04b198a54f96224c23f7548332305758aa3cd9`, plus the Campaign 41 build script/test changes.

- Focused native suite: `10 passed`.
- Full configured suite (`tools/run_tests.sh`): `2,863 passed, 29 skipped, 68 subtests`; self-locator smoke `3 passed`; simulator JavaScript checks passed; `git diff --check` passed.
- API17/ARMv7 shared-object build used Android NDK r23c / Clang 12.0.9. The preserved Honda libraries resolved every imported symbol in the offline static check.
- No ARM emulator runtime load, physical Honda test, production JMCS modification, install, or restoration was performed.

`tools/check_repo_health.py` was run before this report/index update and found pre-existing baseline failures unrelated to Campaign 41: a CL-R0 scope hash mismatch for `tools/build_cl_imp_03_apks.sh` and five existing missing report-index entries (`CL-PUBLICATION-HOOK-ROOT-AUDIT-01`, `CL-T111-CAR-TEST-29-result`, `CL-T111-FRAMEWORK-25`, `CL-T111-GENUINE-MEDIA-INTEGRATION-37`, `CL-T111-ZERO-BUDGET-28-result`). Campaign 41 added its own report to the index; the inherited findings were not altered.

No independent technical or vehicle-safety review was available during this offline change. Publication does not constitute approval to patch or install JMCS. Honda's public material directs control-module reprogramming to an applicable service procedure/bulletin and warns of interruption damage; the exact supported restoration process for this receiver remains unresolved.
