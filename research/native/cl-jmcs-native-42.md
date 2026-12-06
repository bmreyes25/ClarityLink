# CL-JMCS-NATIVE-INTEGRATION-42 — offline receiver modification evidence

## Question → method → observation → conclusion → next action

**Question →** Can an independently authored ARMv7 addition be built for the Honda environment, and can a preserved copy of JMCS be modified and structurally loaded without rebuilding Mitsubishi's source tree?

**Method →** Verified the USB identity and Campaign 41 base; inspected the preserved JMCS ELF/DWARF and the existing private offline rewriter; reran its focused tests; regenerated the same appended-load candidate from the immutable original into a new private USB directory; checked ELF headers, dependencies and relocation bytes; then built and ran the new API17 dynamic-load probe in the existing ARMv7 QEMU environment with the archived Honda Bionic linker and libraries.

**Observation →** The vendor source/build inputs remain absent, but the alternative binary-copy workflow is real. The rewriter recreated the prior private candidate byte-for-byte. The original hash was unchanged and an existing restore copy matches it exactly. The new candidate keeps the original entry point and dynamic dependency list, adds two non-writable PT_LOAD segments, and leaves both dynamic REL tables byte-identical. A bounded prior QEMU trace for that same candidate SHA shows the archived Honda linker resolving its full dependency set and reaching `AT_ENTRY`; the tracer killed it before executing the first JMCS instruction. Separately, the Campaign 41 ClarityLink library now passes an API17 `dlopen`/`dlsym`/call/`dlclose` test under the archived Honda linker in QEMU.

**Conclusion →** A behavior-preserving *offline call-through experiment* and dynamic library loading are technically practical with the current toolchain and archived linker. This is not a maintainable JMCS extension API, full receiver compatibility, or a Type111 implementation. The receiver's real call context, object ownership, authenticated stream binding and MediaCodec/display handoff remain unconnected. `GENUINE_MEDIA_SOURCE_UNAVAILABLE`; `safeForHonda() == false`.

**Next action →** Build a bounded offline harness around a genuine receiver-owned setup context and prove one actual stock callback's inputs, outputs and ownership before attaching any ClarityLink callback. Keep the extension disabled by default and preserve the stock call-through. Do not attempt installation until an independent recovery route and separate reviewed authorization exist.

## Native and executable findings

The original JMCS remains ELF32 little-endian ARM EABI5 `ET_DYN`, entry point `0x13100`, with `/system/bin/linker`, GNU C 4.6.x-era build metadata and 18 direct `DT_NEEDED` libraries. The Campaign 41 API17/ARMv7 shared object is built from the existing independently authored bridge (`setup_dispatch.c`, `honda_setup_bridge.c`, `honda_cflite_adapter.c`). It depends on `libc.so` and `libdl.so`, exposes four bridge transaction symbols and has no text relocations or RPATH/RUNPATH.

The new [`api17_dlopen_probe.c`](../../tests/jmcs/native/api17_dlopen_probe.c) calls `dlopen(RTLD_NOW)`, resolves `cl_honda_setup_bridge_call`, invokes it with intentionally absent bindings and verifies the explicit `CL_HONDA_BRIDGE_BINDING_UNAVAILABLE` result, then calls `dlclose`. This confirms the library's ARM ABI and imports are accepted by the archived API17 linker in the isolated ARMv7 guest. It does not establish loading inside the real JMCS process, Java/JNI registration, SELinux policy, service environment, or availability of the Android media/Binder services.

The private candidate was generated with the existing `isolated_copy_rewriter.py` using `--method appended-PT_LOAD`. Its two call-site redirects lead through independently authored Thumb tail-branch stubs back to their original stock targets. The candidate has 10 program headers versus the original 8; the two added load segments are read-only and read/execute, with no writable+executable segment. `e_entry`, `DT_NEEDED`, `DT_REL`, `DT_JMPREL` and the complete bytes of both relocation tables match the original. The original JMCS file was never modified.

Reproducibility and reversibility were checked on USB:

- Source SHA-256: `cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232`.
- Reproduced candidate SHA-256 matches the prior private candidate: `93418677becb269da60166f51e5a49f7dc5a76ed0967163dbed03acd70353c14`.
- Reproduced restore copy SHA-256 matches the original exactly.
- The private change manifest accounts for all changed original bytes and appended bytes; no unmanifested difference was found.
- A prior ARM/Thumb Unicorn call-through check found matching argument registers, stack, callee-saved registers, LR continuation and returned value for the redirected call. Its downstream stock-function return was modeled, so it proves only the branch/stub ABI boundary.
- A prior paired QEMU trace loaded the exact candidate SHA through byte-verified Honda `linker`, `libc.so`, `libdl.so` and all archived dependencies, then stopped at the relocated JMCS `AT_ENTRY`. No JMCS application instruction ran. The entry/load proof is therefore stronger than static ELF checks but weaker than receiver startup or behavior equivalence.

The original function names and detailed call-site evidence remain in the private USB research corpus. DWARF identifies the setup, display-registration and display-information routines, but most relevant routines are not public dynamic-loader entry points. Campaign 41's callback structure is still an explicit **modeled ABI**. No recovered live JMCS function pointer, registered extension table, or authenticated Type111 provider boundary currently connects it to those internals.

## Integration design and external implementation evidence

ClarityLink can reuse its existing native bridge, persistent provider, ReceiverGeneration, JNI decoder and API17 MediaCodec adapter after a real receiver callback supplies validated session/stream identity, stream and format generations, H.264 access units, timestamps and teardown. Today, the bridge's original-setup and Honda callback bindings are model/test contracts. It has no resolver that can derive accepted authority from an actual JMCS stream object. The missing work is a receiver-context adapter and verified ownership/lifecycle contract, not another receiver or synthetic negotiation engine.

Inspection of public implementation code supports this separation:

- [`carlink_linux` `VideoFrame` and `SourceEvent`](https://github.com/lvalen91/carlink_linux/blob/main/crates/carlink-core/src/lib.rs) separate source events and codec-tagged frame bytes/geometry/timestamps. Its [`GStreamer video sink`](https://github.com/lvalen91/carlink_linux/blob/main/crates/carlink/src/sink/gst_video.rs) changes caps when codec changes, copies owned frame bytes into its asynchronous queue and uses a shallow non-blocking/leaky queue. This is a useful source-to-decoder boundary pattern, but its frame record omits ClarityLink's session and generation identity, and the project is not the Honda receiver.
- [DiPlay](https://github.com/shihabal3amri/DiPlay) and [ChairPlay](https://github.com/NumberOneBot/ChairPlay) are independent receiver applications; ChairPlay's experimental AltScreen is managed by its own receiver/decoder stack. They do not expose a plugin contract for this JMCS. Their GPL-3.0 licensing also means no code was copied into ClarityLink.
- [LIVI](https://github.com/f-io/LIVI) is a separate accessory-side receiver. Its authentication options require a legitimate MFi coprocessor/service; this does not grant an authenticated injection point into JMCS.
- [MHI2Q CarPlay RGI](https://github.com/luka-dev/mib2q-carplay-rgi) is a model-specific integration with its own MIB installer, patch/build components and rescue/uninstall flow. It demonstrates that vehicle-specific native/framework integration can be engineered, while its own documentation warns that backups do not guarantee recovery. Its code, install flow and QNX/MHI2Q contracts do not transfer to Mitsubishi Android/API17.
- PlayPort and experimental accessory identities were not used. No third-party credentials or authentication bypass were introduced.

## Installation, root and recovery boundary

The preserved acquisition evidence records a historical `/system/xbin/su -c id` result of UID 0 and successful fixed read-only block-device reads. It does not identify a verified root-capable file explorer or prove a safe system write/restore workflow. The separate archived Mitsubishi FileManager remains an ordinary user-space file browser. The archived SuperSU-family `su` has privileged operations and unresolved persistent-side-effect branches; `su -c` zero-write behavior is explicitly **not proven** in [40E4](../40E4-zero-write-privilege-path.md).

Original boot/recovery/NOR/system/JMCS/proxy artifacts are present and their hashes have been preserved. That is an integrity-checked archive, not an independent recovery path. No exact-unit boot-independent restore, verified manufacturer receiver-image restore package, or tested recovery after Android/JMCS failure was found in the existing corpus. Honda's public 2018 bulletin concerns a meter update via technician tools and does not restore the JMCS receiver. Mitsubishi service information is subscription-gated and the accessed public landing page does not establish an exact Honda-platform restore procedure. See [Honda bulletin 18-091](https://static.nhtsa.gov/odi/tsbs/2018/MC-10145431-9999.pdf) and [Mitsubishi Service Information access](https://www.mitsubishitechinfo.com/epacarb/svcoverview.jsp). Recovery remains a deployment blocker.

## Decision and limits

- **Source rebuild:** unavailable without Mitsubishi source, headers, build graph and vendor link inputs. DWARF/decompilation is not compilable source reconstruction.
- **Additive library:** now dynamically loads under the archived API17/Bionic linker in the bounded ARM guest. JMCS still has no established plugin registration, and this does not authorize any receiver callback.
- **Offline JMCS modification:** proven as a reproducible pass-through-only structural patch on a new copy. It does not alter authentication, advertise Type111, create a secondary session, deliver video or install anything.
- **Full execution:** not proven. The candidate's QEMU trace stopped at `AT_ENTRY`; no Honda framework, Binder/service startup, live iPhone or Type111 video was present.
- **Restoration:** original source copy can reproduce an exact byte-for-byte file copy. Vehicle restoration after receiver/system/boot failure is not proven.
- **Safety and authority:** no vehicle action, firmware write, installed receiver, authentication change, or third-party credential use occurred. `safeForHonda() == false` remains the deployment gate.
