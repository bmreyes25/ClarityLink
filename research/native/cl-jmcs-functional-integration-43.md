# CL-JMCS-FUNCTIONAL-INTEGRATION-43 — offline receiver-to-library callback

## Question → method → observation → conclusion → next action

**Question →** Can executed code in the original Honda JMCS display-information path call independently authored ClarityLink native code and preserve that receiver operation's returned object?

**Method →** In an isolated ARMv7 QEMU guest, load byte-verified stock JMCS through the archived Honda API17/Bionic linker and archived dependencies. Separately load a private, reproducibly modified copy. The private-only candidate redirects the display-information function's common return tail through a small Thumb trampoline. The trampoline opens a test-only ClarityLink DSO, resolves its exported callback, passes the live return object and status, closes the DSO, restores preserved registers, and resumes the original return sequence. A caller harness validates and releases the returned Honda CFLite dictionary.

**Observation →** The modified candidate called the independently authored DSO three times, once per actual receiver-function call. On each call the callback received the same non-null dictionary pointer and success status returned by JMCS. The harness then read a seven-entry Honda dictionary and released it. Three stock calls and three modified-copy calls had identical normalized field names, value types, and values (42 normalized observations per image). Both runs used the same archived linker, libraries, kernel, and isolated guest configuration; networking was disabled. No vehicle or live phone was involved.

**Conclusion →** A narrow, behavior-preserving JMCS-to-native-library call is technically practical in a private offline executable copy. The callback borrows the receiver-created dictionary only for the synchronous call; it does not retain, mutate, or release it. This establishes code execution and object handoff for one non-security display-info operation. It does not establish a stock JMCS plugin API, a production ClarityLink ABI, a Type111 session, a media callback, or general receiver equivalence.

**Next action →** Recover a legitimate authenticated session's actual stream callback and ownership contract, then bind that contract to ClarityLink's existing provider only if its authority, generation, format, buffer lifetime, and teardown rules are verified. No session-provider interface or genuine Type111 media source is established yet.

## Evidence and scope

- The executable invoked is the preserved JMCS image and a separate offline test candidate. The receiver function itself creates the dictionary; the callback receives that exact object pointer. This is not a synthetic replacement return value.
- The receiver function returned status 0 and a seven-entry dictionary in all six calls. Its observed default configuration included 960 × 540 pixels and 60 fps; zero physical dimensions remain an incomplete/default profile, not a validated cluster descriptor.
- The callback is a test fixture in [`tests/jmcs/native/jmcs_display_callback_probe.c`](../../tests/jmcs/native/jmcs_display_callback_probe.c). Its interface is independently authored for this experiment. It is not exported by stock JMCS, not a Honda API, and not a production authorization mechanism.
- The private candidate preserves the receiver's return value. The test harness acts as caller, releases each returned dictionary after inspection, and does not transfer ownership to the callback. The added callback receives a borrowed pointer synchronously; it must not retain the pointer past the callback.
- Two early private trampoline builds faulted. Signal evidence exposed incorrect ELF-relative branch targets; correction against the archived PLT resolved the issue. The final candidate and the original files remain separate. Private patch bytes, disassembly, proprietary binaries, UUID values, and raw logs remain in the USB-only research directory.

## Integration readiness

The result improves the evidence-backed architecture: an offline JMCS operation can invoke an independently authored DSO from its own execution path and pass a real receiver-owned object. It does **not** mean that the original receiver has a dynamic plug-in mechanism. The test candidate was deliberately patched at one bounded return path.

The function supplies display information only. It does not create an independent authenticated display session, advertise a supported Type111 capability to an iPhone, own a second video stream, deliver H.264 access units, or establish a factory video Surface. ClarityLink's existing provider, ReceiverGeneration, JNI, MediaCodec, and display host therefore remain unconnected to genuine JMCS media. Production authentication stays fail-closed, and `GENUINE_MEDIA_SOURCE_UNAVAILABLE` remains in force.

HondaHack's established Android View composition path remains evidence of graphics reachability inside Mitsubishi's external-display hierarchy. This experiment adds no new physical viewport, Surface admission, display ownership, or warning-priority evidence. The display boundary remains fail-closed when those contracts are unknown.

The existing recovery corpus and root observations remain backups and historical privileged access evidence; they do not prove an independent restoration route. No receiver replacement, privileged write, firmware operation, or vehicle change was performed. `safeForHonda() == false`.

## Experiment record

**Question →** Does a receiver-owned display object cross a real JMCS execution boundary into ClarityLink code without changing the operation's result?

**Method →** Execute the actual receiver function under the archived Honda linker in ARMv7 QEMU; compare stock and privately modified runs; validate callback pointer/status, normalized object fields, and caller release. Keep the executable patch, runtime image, and disassembly private.

**Observation →** Three callback invocations matched three receiver returns exactly by pointer and status. Stock and modified normalized display dictionaries matched across 42 field observations each. Both harness runs completed successfully.

**Conclusion →** A narrow receiver-to-DSO call path is demonstrable and reproducible offline. The handoff is limited to the display-info result and cannot authorize or deliver Type111 media.

**Next action →** Obtain a legitimate authenticated media-provider boundary and exact ownership/lifecycle contract. Without that external interface, further guessed receiver callbacks would not establish authorized media integration.
