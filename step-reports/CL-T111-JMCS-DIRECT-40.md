# CL-T111-JMCS-DIRECT-40 — Direct factory receiver feasibility

## Execution

**Question →** Can the original Honda JMCS be extended in place or through an additive native component so it advertises and handles Type111 while preserving its stock Type110 receiver, and can the existing Honda framework accept ClarityLink video safely?

**Method →** Verified the USB workspace and Campaign 40 reservation; hashed the preserved receiver and recovery archives; inspected JMCS ELF/DWARF/symbols and the screen/session path; reviewed the recovered init service, native load-seam and Control SETUP audits; deodexed the Mitsubishi FileManager APK/ODEX with the USB JADX toolchain; correlated the existing HondaHack display-path and external-display reports; compared public behavior-level references for ChairPlay/DiPlay, LIVI, carlink_linux, and Audi/VW MHI2Q. No receiver was installed, patched, run, or written to. No Honda session was performed.

**Observation →** JMCS is a debug-symbolized ARM EABI5 executable with an existing main-screen and Type110 frame path, but it registers one `gMainScreen`, constructs `/info` from that primary display, and has no verified Type111 Control SETUP response/listener/security/decoder path or external authorized media sink. The source ramdisk shows the receiver starts as `class main`; there is no active plugin/preload. The Mitsubishi FileManager browses USB mount paths but is not shown to be root-capable. Recovery images and whole-device/partition archives are preserved and hash-consistent, but restoration is not proven. HondaHack's renderer is an injected View in the factory external-display process; the physical viewport and warning precedence remain unknown.

**Conclusion →** No compatible receiver extension can be safely built as an additive preload from the current callback ABI: the screen registration is singleton and does not supply a Type111 setup/media path. A modified JMCS is architecturally the direct location for those functions but has no deployment/recovery readiness. No source code change was justified; implementing an advertisement-only patch or a disconnected preload would misrepresent functionality. Production Type111 and vehicle deployment remain fail-closed.

**Next action →** Obtain a supported receiver integration contract/build artifact and independently verified boot-independent recovery evidence. Until then, keep the stock receiver untouched. No physical diagnostic is recommended because a stock Type110 session cannot expose a second stream that JMCS does not advertise/accept.

## Direct findings

The public-safe evidence matrix and method-level consequences are in [`research/native/cl-t111-jmcs-direct-40.md`](../research/native/cl-t111-jmcs-direct-40.md). Proprietary binaries, exact private paths, deodexed code, raw disassembly, and hashes stay in the USB private research tree.

The earlier `jmcs-load-seam-audit.md` incorrectly stated that the init service source was missing. Step 41C had already recovered it; this report corrects the conclusion without editing the historical report. `setenv` support in Android init means `LD_PRELOAD` can be configured syntactically, but would require a persistent boot-ramdisk change. It does not prove that `jmcs` safely supports interposition, that the singleton registration may be extended, or that a Type111 stream is handled.

## Verification

- Workspace launcher: UUID and storage guard passed; USB free space was 121 GiB.
- Original JMCS SHA-256: matched the expected preserved identity.
- Clarity proxy SHA-256: matched the expected preserved identity.
- Original/verified `boot.img`, `recovery.img`, `nor-whole-device.img`: corresponding pairs hash-matched; restoration remains unproven.
- JMCS binary inspection: ARM EABI5, dynamic ELF, debug information present; private symbol, DWARF statistics and function disassembly retained on USB.
- FileManager: APK manifest and its paired `FileManager.odex` were inspected. JADX produced some method decode errors; no complete decompilation claim is made. Recovered USB accessor browses/list files; no root/remount path appeared in inspected code.
- Source compilation/API17 execution: not run for this report; no receiver-facing implementation was justified by the discovered contracts.
- Vehicle writes/receiver replacement/physical display test: not performed.
- Public source/code diff: documentation only; exact public safety scan and repository-health status will be recorded in publication verification.

## Existing system vs. project state

- Factory Type110, audio, calls, Siri and controls remain stock-owned by the original JMCS in this work.
- ClarityLink's existing MediaCodec/provider path is ready to own a secondary stream only after a legitimate, session-bound Type111 producer contract supplies data. JMCS currently supplies no such handoff.
- `safeForHonda() == false`.
- `GENUINE_MEDIA_SOURCE_UNAVAILABLE`.
- Independent technical review: not yet submitted.
- Decisions without additional owner guidance: selected a documentation-only evidence closure and declined receiver/preload code because the on-unit load/restore and stream contracts are unproven; this avoided manufacturing a nonfunctional or unsafe integration claim.
