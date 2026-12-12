# Campaign 71 — native secondary response assembly

Baseline 3374dc0 on [PR #213](https://github.com/bmreyes25/ClarityLink/pull/213), issue #60.
Accepted version remains **0.0.1.16**. Offline only. `safeForHonda() == false`.

**Question** — Must the extension mutate the factory response or obtain a
Honda secondary constructor to contribute a serializable display?

**Method** — Follow [Campaign 66's pinned Audi and Škoda references](CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md)
for receiver-local preflight, separate presentation and stock fallback.
No imported code, private data, authentication changes or QNX techniques.

- **A, deployment goal.** An authorized JMCS owner could select an alternate
  result before encoding and retain its untouched response for fallback.
  A call with scoped generation, borrowed primary, accepted features and
  withdrawal notification suffices for this operation. No raw session pointer
  or writable stock dictionary needs to escape. No such invocation is proven.
- **B, separate receiver.** The GPL-3.0 [xcertplay mobile build](https://github.com/shilapi/xcertplay/blob/1298fb35e29ee30e7bd849cb0e751b52aa22a13f/mobile/build.gradle.kts)
  requires API 28, AndroidX Compose and shared modules. Its [optional second
  display](../docs/research/references/xcertplay-type111-architecture.md)
  would exercise another receiver's output. Porting it to API 17 would still
  leave Type110 continuity and delegation to our provider unproven.
- **C, implemented within A.** Configure geometry and explicit lab FPS, then
  register once in the existing display state. `cl_info_copy_lab_server_info`
  checks the exact primary array, obtains a private retaining shallow copy,
  reuses the owner array builder without implicit registration, verifies the
  replacement and rechecks eligibility. Only the session owner may serialize
  the result within that operation. On rejection use stock. After withdrawal
  another read cannot recreate the secondary. Existing SETUP, transport,
  AuthorizedMediaProvider, JNI and display paths remain separate and unchanged.

**Observation** — CoreFoundation binary output from the previous descriptor
added two failures in the project Python validator, missing maxFPS and invalid
geometry. Explicit generation-bound FPS (1–120) and matching host size limits
correct the mismatch. The test reads the new response via plistlib and pairs
its 24 fps secondary with the existing host primary for display validation.
It separately checks original object identity, unrelated metadata, failed
insertion and withdrawal. This comparison tests display shape only.

With NDK r23c and the guarded legacy emulator, `pytest -q tests/jmcs/native`
passed 15 tests with one unrelated x86 preload skip. Host ASan/UBSan, Thumb
Unicorn and the Android 4.2.2 ARMv7 softfp/VFPv3-D16 shared library ran.
The ARM probe imports the new entry and checks the 30 fps fixture, primary
identity, copied response and balanced cleanup using test callbacks. Only
the host executes actual plist encoding. No JMCS or iPhone was exercised.

**Conclusion and next action** — Step 2 still needs receiver compatibility
evidence for the descriptor, geometry and rate. Compare a permitted receiver
encoder's stock and contributed output with all other fields held constant.
Step 3 needs legitimate initialized invocation and revocation. Step 4 needs
genuine stock, augmented, rejected and restored responses with Type110
continuity. No ordinary Honda capture supplies this authority. No vehicle
changes, independent review or physical safety claims.
