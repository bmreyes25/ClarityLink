# CL-JMCS-FUNCTIONAL-INTEGRATION-43 — execution report

## Result

This campaign demonstrates actual offline communication from executed JMCS receiver code to an independently authored ClarityLink native shared library. A private ARMv7 candidate redirects one receiver display-information return through a test-only callback DSO, then resumes the original return path.

The callback received the exact non-null Honda CFLite dictionary pointer and success status returned by the receiver function on three calls. The caller harness inspected the seven-entry dictionary and released it. A fresh stock run and the modified run produced identical normalized field names, types, and values across 42 observations per image. Both completed in the reused API17 ARMv7 QEMU guest using the archived Honda linker and dependencies with networking disabled.

This proves one bounded receiver-to-library call path in an offline private candidate. It does not establish a stock plug-in API, authenticated Type111 negotiation, a video-frame callback, Surface presentation, or vehicle compatibility.

## Work performed

- Verified the USB workspace launcher and volume identity; all campaign output and temporary data resolved to the USB filesystem.
- Verified PR #196 remained open at the expected head and stacked base. Created a guarded USB worktree from that exact head and reserved the explicit source/report scope.
- Built the independently authored API17/ARMv7 callback fixture in [`tests/jmcs/native/jmcs_display_callback_probe.c`](../tests/jmcs/native/jmcs_display_callback_probe.c).
- Used actual receiver code from the archived JMCS image. The candidate's callback trampoline is a private experiment; no proprietary binary, patch bytes, disassembly, UUID, or raw QEMU log is in Git.
- Ran three receiver calls in the stock image and three in the modified candidate. Each modified callback record matched the live return pointer and status. Both images returned a seven-entry dictionary, and both harnesses released each returned object.
- Compared the normalized receiver output: 42 field/type/value observations per image; the comparison matched. The default profile reports 960 × 540 and 60 fps but has zero physical dimensions, so it is not a validated cluster configuration.
- Preserved the private candidate, generator, DSO, QEMU images, logs, hashes, and evidence manifest under `ClarityLinkStudio/research-private/CL-JMCS-FUNCTIONAL-INTEGRATION-43/` on USB.

## Verification

- API17/ARMv7 NDK r23c shared-library build — passed; ELF32 ARM with Bionic `libc`/`libdl` dependencies.
- Archived Honda linker + ARMv7 QEMU modified candidate — passed; three actual receiver calls, three callback pointer/status matches, dictionary checks and releases.
- Archived Honda linker + ARMv7 QEMU stock image — passed; three actual receiver calls and dictionary checks/releases.
- Stock/modified normalized dictionary comparison — passed, 42 observations per image.
- `automation/launch-workspace.sh --check` — passed; correct USB UUID, reserve, SDK/NDK and JDK verified.

- `python -m pytest -p no:cacheprovider -q tests/jmcs/native/test_jmcs_extension_proof.py tests/jmcs/native/test_setup_dispatch.py` — 2 passed, 2 skipped.
- `git diff --cached --check` — passed.
- `tools/check_public_safety.py --staged --trusted-ref origin/codex/cl-jmcs-native-integration-42` — `PUBLIC_SAFETY_PASS`, four scoped files.
- `tools/check_source_discovery.py --repo .` — `IGNORED_SOURCE_COUNT 0`.
- `tools/check_repo_health.py` — reports six inherited issues (one CL-R0 source-scope hash mismatch and five old step-report index omissions); curated links have zero broken entries, and the new report is indexed. No issue points to this campaign's changed files.

No full repository regression suite was run: the core receiver, decoder, and provider code are unchanged. The new callback fixture was compiled for API17/ARMv7 and executed through the real offline JMCS path in the paired ARM guest run above.

## Remaining boundaries

- The callback belongs to an independently authored test fixture; it is not a recovered Honda callback ABI or an existing JMCS plug-in interface.
- No session object, independent stream, H.264 unit, authenticated media provider, or production ClarityLink media engine was passed through JMCS.
- Display geometry is incomplete and no video Surface, visible presentation, physical viewport, or warning precedence was exercised.
- Genuine Type111 source remains unavailable. Recovery remains unproven; archived backups are not a validated restoration route.
- No physical vehicle was modified or accessed. No authentication/session protection was changed. `safeForHonda() == false` and `GENUINE_MEDIA_SOURCE_UNAVAILABLE` remain in force.
- Independent technical review and hosted CI are pending; no review is claimed by this report.
