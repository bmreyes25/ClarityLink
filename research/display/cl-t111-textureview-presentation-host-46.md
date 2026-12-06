# CL-T111 end-to-end display-host integration (offline lab)

## Question → method → observation → conclusion → next action

**Question →** Can the existing standalone `Presentation` host provide a single, host-owned TextureView Surface to the existing API-17 H.264 decoder, with generation checks and teardown, without creating a competing SurfaceView?

**Method →** Added an opt-in path to `SecondaryDisplayHost` for its existing `HostedContentListener`. Built a permissionless API-17 instrumentation APK with the USB SDK/JDK, then ran the existing TextureView lifecycle test and a new integrated test on the already-running isolated API-17 ARM emulator. The integrated test used the existing synthetic 32×32 Type111 H.264 fixture, `TextureViewVideoOutput`, `SecondaryDisplayHost`, and `Api17SurfaceH264Decoder`. It exercised stale generation rejection, EOS, and host dismissal. No emulator was rebuilt and no vehicle or receiver service was accessed.

**Observation →** The Presentation root contained only the host-provided TextureView; the host did not add its fallback SurfaceView. A valid TextureView Surface reached the existing Surface callback. The API-17 MediaCodec adapter accepted the fixture, submitted at least one decoded frame to that Surface, drained EOS without error, and was synchronously closed when the host withdrew the Surface. A stale generation was rejected. The focused instrumentation run passed four tests. The guest exposed only Display 0 (800×480); no second display was available.

**Conclusion →** ClarityLink now has an executed offline connection from its existing Presentation window host through its existing TextureView output to its existing API-17 MediaCodec decoder Surface, including Surface withdrawal and decoder cleanup. This verifies framework-level Surface submission on the emulator's primary display only. It does not demonstrate Honda Display 1 admission, Android/SurfaceFlinger scanout, NVIDIA Tegra decoding, factory ownership handoff, genuine Type111 media, or the native `ReceiverGeneration`/`AuthorizedMediaProvider` ingress. Production authority and `safeForHonda()` remain fail-closed.

**Next action →** The next complete-pipeline dependency is a legitimate receiver-owned Type111 H.264 callback with negotiated format, session/stream generations, buffer ownership, and teardown. A separate Honda admission/ownership observation is also required before a Presentation can be used on the factory Display 1. Do not treat this emulator result as authorization for a vehicle display change.

## Implementation

`SecondaryDisplayHost` previously invoked `HostedContentListener.presentationRoot(root)` but also unconditionally inserted its own SurfaceView. Those two producers could occupy the same presentation bounds. The host now omits its fallback SurfaceView only when the listener explicitly implements `HostedContentListener`; ordinary listeners retain the established SurfaceView path. `hostedSurfaceChanged(generation, surface)` forwards only a valid active hosted Surface to the existing listener callback, rejects stale generations, and accepts a matching null Surface during synchronous host teardown so a decoder owner can release before the TextureView releases its Surface wrapper. The public API remains an app-side Surface ownership path; it grants no Mitsubishi or Honda display capability.

The focused instrumentation test attaches `TextureViewVideoOutput` as the sole child of the actual lab Presentation root. It forwards the Surface lifecycle into `SecondaryDisplayHost`, uses the existing decoder on the synthetic Type111 fixture, checks stale-generation rejection, completes EOS, and releases the decoder synchronously on host withdrawal. All fixture and APK data are synthetic and remain in ignored USB build output.

## Executed verification

| Check | Result |
|---|---|
| API-17 Java compilation and permissionless APK signing | Pass (JDK 17.0.21; API 17 SDK; USB paths) |
| Reproducible verifier (`tools/verify_cl_t111_end_to_end_46.sh`) | Pass; rebuilds/runs API 17 ARM instrumentation and the configured repository suite using the existing guest |
| `TextureViewVideoOutputLifecycleTest` | Pass |
| `SecondaryDisplayHostTextureViewHostTest` | Pass, 3 tests |
| Combined instrumentation | `OK (4 tests)` |
| Configured repository suite (`tools/run_tests.sh`) | 2,858 passed, 34 skipped, 68 subtests; smoke and simulator checks passed |
| Repository health index audit | Existing base failures: CL-R0 source-review hash mismatch and five older step reports missing from `EVIDENCE_INDEX.md`; no affected path changed here |
| TextureView framework callbacks / visible composition | Surface created and decoder output submitted; no pixel screenshot or physical scanout claim |
| Honda Display 1 admission / OEM ownership | Not tested; emulator had Display 0 only |
| Genuine Type111 source | `GENUINE_MEDIA_SOURCE_UNAVAILABLE` |
| Physical Honda or factory service operation | Not performed |

Build and runtime artifacts were written under the USB worktree's ignored `build/` directory. The build used the guarded no-space USB alias and USB temporary directory. This report contains no firmware, private captures, receiver identifiers, credentials, or proprietary analysis.
