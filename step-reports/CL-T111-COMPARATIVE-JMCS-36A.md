# CL-T111-COMPARATIVE-JMCS-36A — comparative surroundings and provider boundary

## Outcome

QUESTION → METHOD → OBSERVATION → CONCLUSION → NEXT ACTION

Do the Civic surroundings expose a useful Type111 receiver path? I compared the actual Civic and Clarity APK, JAR and ODEX files using ZIP entry hashes, binary manifest decoding, ODEX class/method inventories, and targeted disassembly. Both native JMCS copies and the CarPlay proxy remain identical as previously established. CarPlayService changes its power broadcast handling, while ExternalDisplayOutService differs in product-specific phone, audio, navigation and meter behavior. The compared API JARs expose no added class or method inventory. No Type111 pixel transport or Surface handoff was established. Preserve the factory service boundaries as compatibility constraints; obtain a legitimate media source and physical display contract before deployment.

The public-safe [comparison matrix](../research/carplay/jmcs2-capability-comparison.md) gives artifact-level findings and confidence. Detailed inventories and disassembly are private on USB. Hash differences alone were not treated as behavioral evidence.

## Implementation

`tools/compare_mitsubishi_receiver_artifacts.py` now rejects path traversal, symlink escapes, unexpected file types, and output outside the USB volume. Three focused tests pass. A fresh run against the real artifact trees reports 3 identical, 16 different, 1 unavailable.

`AuthorizedMediaProvider` is an independently authored, bounded ownership and identity handoff that feeds the existing `ReceiverGeneration::ingest` path. It carries session and stream identities and generations, Annex-B H.264 access units, optional codec configuration, timestamps, dimensions, EOS, and failure results. It caps the queue at eight access units and four MiB. It retains payload ownership until consumption or close. The only available authority is explicit synthetic lab mode; production construction and synthetic-on-production attempts fail closed. The Android JNI lab route exercises this provider with the existing per-stream MediaCodec factory and Surface outputs. No independent receiver lifecycle manager was added.

## Verification

- Native provider test: PASS, including unauthorized source, counterfeit authority, stale generations, bounded queue, secondary failure isolation, primary continuity, and cleanup.
- Existing R7B native receiver test: PASS, including 100 decoder lifecycle cycles.
- Python comparison utility tests: 3 passed.
- Full repository Python regression: 2,850 passed, 32 skipped, 68 subtests. An initial run had six Unix socket path failures because the USB temporary path was too long. All seven affected tests passed with the shorter USB alias; the full run then passed.
- API17 ARMv7 library and signed APK: built. The owned Android 4.2.2/API17 emulator reported ARMv7 and logical displays 0 and 1. Focused integrated provider result: PASS; Type110 32×32, four synthetic access units and three Surface submissions; Type111 64×64, two synthetic access units and one Surface submission; secondary failure isolation, stale generation rejection, EOS and cleanup passed. The emulator was stopped.

These are synthetic laboratory results. A legitimately sourced genuine CarPlay encoded media provider remains unavailable. Independent visible pixel readback, Honda display ownership, independent recovery, Tegra 3 concurrent decoder capacity, and any physical Honda run remain unproven. `safeForHonda()` remains false; no vehicle changes were made.
