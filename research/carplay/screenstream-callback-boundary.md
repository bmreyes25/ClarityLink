# Original JMCS ScreenStream callback boundary

**Question →** Can the recovered JMCS callback path distinguish independent streams, and is its existing callback registration a usable secondary-stream boundary?

**Method →** Verify the established receiver SHA-256, inspect the original `jmcs` and `libcarplay_proxy.so` dynamic exports with the pinned NDK `llvm-nm`, and query the same `jmcs` DWARF typedefs with `llvm-dwarfdump`. Reconcile those types with the version-matched `StartSession`, `ScreenCopyMain`, and SETUP traces. No executable was modified or run for this audit.

## Observation

- The original `libcarplay_proxy.so` exports one registration/unregistration pair for a screen callback table. Its registration routine stores six 32-bit function pointers (24 bytes) and rejects a second table. The table methods are Initialize, Finalize, SetProperty, Start, Stop, and ProcessData.
- DWARF identifies `ScreenStreamRef` as an opaque pointer. Initialize is `OSStatus(ScreenStreamRef, CFLDictionaryRef)`; Finalize is `void(ScreenStreamRef)`; Start is `OSStatus(ScreenStreamRef)`; Stop is `void(ScreenStreamRef)`. ProcessData receives a `ScreenStreamRef`, byte pointer, size, 64-bit timestamp, property dictionary, completion callback, and one pointer whose pointee type is unresolved. SetProperty has a CoreFoundation-compatible object/flags/key/value callback shape.
- Therefore the single global callback table does **not** prove that only one stream reference can be dispatched. A single table may be able to manage multiple stream objects through their separate references. Concurrency and per-stream callback isolation have not been executed or proven.
- Dynamic-symbol inspection of the exact `jmcs` finds exported `ScreenStreamProcessData`, `ScreenStreamStart`, `ScreenStreamStop`, and `_ScreenStreamSetProperty`. `ScreenStreamCreate` exists internally but is not a dynamic export, so an additive DSO cannot link to the constructor as a supported public symbol.
- The observed Honda path creates one configured main screen; `CopyDisplaysInfo` selects `ScreenCopyMain`; receiver SETUP skips Type111. No phone-originated Type111 session currently reaches this callback family. The ScreenStream callback reference also does not by itself carry the project's authenticated parent/session/connection/generation contract.

## Conclusion

The current callback registration is a singleton **table**, not a proven singleton **stream** limit. Do not register a second table. A viable design is one version-matched callback multiplexer plus independently owned secondary-stream state keyed by its own stream reference and authenticated receiver generation. The provider, decoder, and renderer handoff is already implemented behind that owner. Creating or authorizing a second JMCS stream still needs an internal receiver boundary because the stock `ScreenStreamCreate` constructor is not dynamically exported and the existing SETUP path does not create Type111.

This corrects the earlier stronger claim in `receiver-multidisplay-audit.md` that a second stream necessarily requires replacing the callback dispatch contract. It does not establish a production hook, authenticated stream creation, actual Type111 media, or Honda compatibility.

## Next experiment

Trace the exact `ScreenStreamCreate` call-site arguments and the associated Initialize/Start/Stop/Finalize ownership in the private, hash-matched offline copy. Then use the existing offline QEMU execution environment—without emulator recovery—to determine whether one stock stream can be preserved while an independently created stream reference follows its own callback lifecycle. Keep any modified executable and raw logs private; compare stock Type110 callback and output behavior byte-for-byte. If the internal constructor arguments or rollback ownership cannot be established, stop that construction experiment and continue with an independently implemented session-bound secondary manager at a separately proven Type111 SETUP boundary.

That experiment would test generic receiver stream ownership only; it would not prove an iPhone accepted Type111 session. The comparative [MHI2-altScreen Screen B notes](https://github.com/joeyQuery/MHI2-altScreen/blob/main/docs/native-screen-b.md) show one different HARMAN receiver using its own version-specific Screen B/session machinery and stub sink while leaving stream A on the stock path. This informs the independent-lifecycle shape only; no Audi interface, address, ABI, authentication, or display behavior transfers to Honda.
