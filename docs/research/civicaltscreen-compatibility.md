# CivicAltScreen compatibility with ClarityLink

[Reviewed tree](https://github.com/carl0sra1n/CivicAltScreen/tree/4d1bb75508142f1fbaed76ca6445208072f3cb56) by carl0sra1n, repository created December 14, 2026 UTC. [Six commits](https://github.com/carl0sra1n/CivicAltScreen/commits/4d1bb75508142f1fbaed76ca6445208072f3cb56) cover release (82d0164), rename (cdf5477), main frame rate (cef75f1), metadata and recovery (fccef58), both rates (a4edef7) and left artwork layout (4d1bb75). The README credits ClarityLink 37c43aff as inspiration. No license identified. No source imported or deployment executed.

**Reported.** The author describes Apple and Google Maps on a 2016 Civic cluster alongside center CarPlay with iOS 27.0.1, page changes, reconnect and compass restoration. The tree contains implementation and build material. No committed demonstration, timing trace, capture or hardware test result independently establishes simultaneous output, warning priority, stability or passenger controls. The current generator defaults agree with the left artwork layout (x 196, width 388) while an older setup paragraph describes a different inset. Treat neither as Clarity calibration.

**Clarity adaptation decision.** The checked-in deployment path depends on a root-loaded Xposed module, an `LD_PRELOAD` wrapper that intercepts and patches the running Civic JMCS process, direct Type111 decryption inside that process, and an optional boot script change. Do not run these scripts against the Clarity or carry over the Civic firmware offsets, display geometry, service hooks, or persistence method. The Clarity integration remains Architecture A: preserve the factory JMCS session and Type110, and connect through a documented, authorized owner boundary to the existing ClarityLink provider and display host. That owner boundary and the Clarity-specific page, warning, camera, and restoration contracts are not established. No Clarity build or physical output can be claimed from this comparative repository.

| Layer | Civic evidence | Clarity comparison | Classification |
| --- | --- | --- | --- |
| Hardware | MY16ADA Andromeda, Tegra 3 | MY16ADA HMCTRT, Tegra family | Comparative |
| ABI | ARMv7 | ARMv7 Android builds, private ABI unverified | Compatible at target level |
| Runtime | 4.2.2 API17 | 4.2.2 API17 | Identical declared level |
| Factory apps and receiver | Mitsubishi JMCS 1.F186.69 platform | 1.F1A2.45 platform, JMCS, shared receiver revision unknown | Different firmware |
| Graphics | Display 1 SurfaceView | Display-specific context and TextureView | Compatible API, different ownership |
| Decoder | Concurrent hardware decode reported | Two NVIDIA instances each produced 28/30 frames with CarPlay disconnected | Comparative |
| ExternalDisplay | Factory page integration | No authorized page and visibility contract | Unknown |
| Logical screens | Main 800×480, secondary content 584×192 | Both logical modes 800×480, EDID timing separate | Different coordinate layers |
| Physical aperture | Offset content with nested safe region | Visible bounds and scale unmeasured | Unknown |
| Warnings and camera | No Clarity evidence | Require priority and restoration evidence independently | Unknown |
| Native dependencies | Platform-specific additions | NDK and ordinary linkage tested, private compatibility unknown | Inferred subset only |
| Lifecycle | Page hiding and unplug restoration reported | Host invalidation and lab withdrawal tested | Comparative |

**Component decisions.** A means implemented locally, B partial, C needs qualification, D independent gap, E external prerequisite. No category implies vehicle acceptance.

| Gate | Responsibility and decision |
| --- | --- |
| .17 | A lab construction and validation. A map a safe region through scaling and clipping. E applicable field definitions, mapping, feature semantics and validator. |
| .18–.19 | E initialized owner, publication and revocation. B generation checks and local restoration. Firmware-specific interception supplies no transferable owner API. An authorized host can retain the primary and validate a generation-bound request itself. |
| .2 | E genuine iPhone negotiation. Keep both streams distinct. No inferred capability from UI. |
| .3–.4 | B staged setup, delivery confirmation and transport abstractions. E actual authorized peer and transport. |
| .5–.6 | E legitimate media source and security integration. A bounded AuthorizedMediaProvider and ReceiverGeneration handoff. C recovery at configuration and random-access boundaries. Avoid replay across generations. |
| .7 | C JNI, API17 buffer and surface codecs, independent window and cleanup. B visibility. Unknown page, warning or camera priority must withhold display. Keep Now Playing confined to fixtures and factory controls untouched. |
| Stability | C repeated withdrawal, loss of surface and fresh generation. Require concurrent primary continuity, bounded latency, memory and restoration on target. |

[Clusters](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) by alexpotv supports separating Android presentation from receiver internals. Alex offered attributed adaptation. No repository license identified, redistribution terms unresolved. [CarPlay-CRV](https://github.com/lylechencm-xh/CarPlay-CRV/tree/5258a3feaa950bdd12b0c7ae0804bcc05c769b78) and [DiPlay](https://github.com/shihabal3amri/DiPlay/tree/bf1238ee49dde1f23dd0b8ced1f46893107095f8) identify GPL-3.0 at repository level. CR-V queue capacity and keyframe retry pacing are useful comparisons. Inherited DiLink display logic supplies no Honda Type111 evidence. No third-party code incorporated.

**Decision.** Prioritize Civic for downstream Honda comparisons and retain Audi for responsibility separation. A fixed navigation window need not own the receiver. Neither a firmware update nor preexisting secondary constructor is logically necessary. No authorized integration boundary was established. Preserve Type110 and all factory functions. The existing owner-only visual check can constrain visible bounds only.

## Transfer limits

The two Civic safe rectangles (x, y, width, height) are (196, 0, 388, 192) and (40, 18, 504, 146). Neither is a panel measurement. Keep encoded size, logical display, content offset, fit or crop, safe margins and physical aperture separate. Use a measured aperture to reject clipping. Do not infer physical size from logical density.

Civic's native build defaults to an API21 compiler target. Its Java build uses platform 36 with D8 minimum 17 and manifest minimum and target 17. Check each native dependency and imported symbol against API17 and check Java calls separately on Dalvik. No Civic binary was qualified. [Android Presentation](https://developer.android.com/reference/android/app/Presentation) supports a display-specific context. IndependentDisplayWindowHost remains the candidate pending actual permission, page visibility, warning priority and restoration evidence. Preserve a valid surface only within its ownership period. Withdraw on uncertainty, release on loss and resume with current configuration and random access. Do not assume later [MediaCodec](https://developer.android.com/reference/android/media/MediaCodec) surface replacement APIs.

Before importing any source obtain a [license](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/customizing-your-repository/licensing-a-repository) or written grant covering identified revisions, modification, source and binary redistribution, attribution, notices and downstream terms compatible with this project. Confirm separately with Alex. Exclude protected integration regardless of permission.

## Offline qualification

* Could a configuration change stall independent work? A blocking close delayed queue observation for two seconds. Retire the binding before closing outside the queue lock and fence rebind. The host regression passed under ASan and UBSan. Keep AuthorizedMediaProvider's eight entries and 4 MiB budget with one entry and 2 MiB reserved for primary. The separate multi-display prototype accepted an overflowing unsigned budget in a boundary test. Its declared sizes cannot measure graphics use. Retain one owner.
* Could the synthetic secondary restart? First ARM run rejected media as stale. The test-only JNI path now separates delivery and peer events before media. On API17 ARMv7 Dalvik, green fixture readback, restart, stale rejection, failure isolation, EOS and cleanup passed. Over 60.05 seconds each stream submitted 821 frames, with p95 times of 85.9 and 69.2 ms. Initial p95 exceeded five seconds. Sample PSS was 6,183 KiB. These tiny 32×32 and 64×64 fixtures measure neither peak graphics memory nor Tegra throughput. Secondary withdrawal left one decoder and one stream. Host integration completed 100 cycles.
* Can UI changes stay local? RendererViewport and ClarityLinkContentView support navigation alone or a synthetic track panel. Bounds and invalid edits are tested. API17 compilation and APK builds passed. Visual composition, live metadata and vehicle use remain unqualified.

## Installation and recovery contract

1. Temporary lab operation requires an explicitly selected disposable emulator, matching API, ABI and package identity, absent prior package and manual launch. No startup registration. On loss of eligibility withdraw secondary immediately. Stop and uninstall after the run. Two R7C2 package cycles verified package and data directory absence including a reinstall. This covers the fixture package only.
2. Permanent mode stays disabled. Require separate owner approval and qualification of supported package installation, signer and version checks, retained validated settings and an accessible disable and uninstall path. Before any supported startup registration, record its inverse in private app storage. Require fresh ownership, surface, page, warning and camera status at startup and throughout operation. Unknown means withdrawn. Allow at most two retries for transient resource failures with fresh eligibility, then disable. Never modify boot scripts or factory software.
3. Restore by disabling startup and intake, invalidating generations, withdrawing the view, draining workers, releasing codecs before surfaces and closing provider resources. Remove owned registrations. Reverse recorded settings only if still at our written value. Verify each step before marking complete. Treat already absent resources as released. Resume unfinished entries after interruption, report conflicts and retain the journal until resolved. Remove owned files and package last. Verify absence, unchanged settings and normal factory display, controls, voice, audio, warnings and camera operation through separately approved observations. Interrupted permanent removal remains untested.

Keep diagnostics to version, compatibility verdict, decoder and view state, frame counts, queue occupancy, timing, memory samples, retry counts, configuration errors and cleanup outcomes. No real frames, personal metadata, session data or raw device records.

## Next decision

Keep 0.0.1.16 accepted and safeForHonda() false. Require a versioned secondary descriptor definition and positive and conflicting validation examples. An authorized receiver could validate an immutable request internally, retain the primary and return a revocable registration bound to the current generation. Establish lifetime, invalidation and in-flight withdrawal before testing receiver-generated publication and restoration. Actual iPhone negotiation and independent Type111 media remain open. A prior full application HTTP success and worker-only startup without the same request do not establish a regression.

See the [stationary observation proposal](../status/owner-display-check.md). No live experiment is authorized.
