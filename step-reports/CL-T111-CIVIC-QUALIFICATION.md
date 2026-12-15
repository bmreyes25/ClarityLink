# CL-T111-CIVIC-QUALIFICATION — offline source and display qualification

Date: 2026-12-14. Repository checkpoint before this task: `c3442c69d1ba39d751e398a9f782a1c937748d74`, PR #213. Reviewed CivicAltScreen source revision: `4d1bb75508142f1fbaed76ca6445208072f3cb56`.

## Question and method

Can the existing ClarityLink receiver-bound API17/ARMv7 decoder path handle project-owned navigation-sized streams, and which ordinary CivicAltScreen components should be adapted? The source was reviewed alongside existing ClarityLink renderer/provider/decoder code and indexed Clarity archives. A bounded FFmpeg generator produced 90-frame, 30 fps Annex-B Baseline H.264 profiles at 800×480, 640×400 and 584×192. The existing R7C2 harness was extended behind an opt-in build flag and new case. The APK was temporarily installed only on the pinned API17/4.2.2/ARMv7 guest.

## Source provenance and component decisions

The owner reports developer permission to use CivicAltScreen. The original private correspondence was not reviewed, so exact attribution, modification and redistribution terms remain unverified. The source revision is recorded above; its repository has no license file. No Civic source or binary was copied. The user-provided source description and repo README identify `native/hook.c` as an in-process JMCS Type111 decryption/interposition path and `Cluster111Hook`/`NowPlayingTracker` as Xposed hooks into protected JMCS, ExternalDisplay and AVAP behavior. Root, `LD_PRELOAD`, bind-mount, and optional boot-persistence deployment are excluded. Civic geometry, page identifiers and OEM controls are not transferable to the Clarity.

`OverlayRenderer` paints an ordinary visual layout, but it depends on `Cluster111Hook.IOverlayRenderer`, `NowPlayingTracker.State`, private OEM metadata hooks, and unvalidated hot-reload configuration. ClarityLink already has a bounded, validated renderer/viewport, clipping/scaling, navigation-only mode, optional synthetic track panel, and day/night fixtures. The qualified decision is reuse of ClarityLink's existing components; a duplicate renderer or Civic coordinates would add no justified functionality. See the [compatibility record](../docs/research/civicaltscreen-compatibility.md) for the A–G component matrix and archive comparison.

## Implementation and tests

- Added an opt-in synthetic H.264 workload generator and ffprobe test. `python3 -m unittest tests/tools/test_civic_qualification_media.py` passed; all profiles had the expected dimensions, 90 frames, declared 30/1 fps and Constrained Baseline profile.
- Extended the existing API17 runtime activity to use the profiles through the current receiver, JNI provider, MediaCodec and display surfaces. Existing 32×32/64×64 case remains unchanged.
- Built a signed API17 `armeabi-v7a` APK successfully. Build output verified for min API17; the pinned native library was packaged. The build script now creates Java/D8 argument lists without splitting the USB workspace path at spaces.
- The exact API17 ARMv7 emulator identity and secondary overlay were verified. The qualification app ran six access units per stream. The 640×400 secondary emitted one Surface submission; the 800×480 primary emitted zero. The activity correctly returned `RESULT=FAIL` and stopped before the 60-second workload. A first unpaced 90-frame priming run was stopped after the thread remained in the decoder path; the bounded six-frame rerun exposed the missing primary output.
- `PYTHON=.venv/bin/python ./tools/run_tests.sh` passed: 2,927 tests passed, 43 skipped, 68 subtests passed; self-locator smoke checks and simulator JavaScript checks passed; capture-backed replay scripts were explicitly skipped because their private fixtures are not CI inputs. The suite reported all configured offline checks passed.
- The temporary package was uninstalled and the owned emulator stopped. No Civic 584×192 runtime, timed soak, reconnect/withdrawal measurement, permanent-startup test, vehicle command, or physical display observation occurred.

## Conclusion and next action

The API17 ARM software-emulation result is partial and fails the high-resolution dual-output gate. It demonstrates one 640×400 secondary Surface submission, not stable dual-stream operation, physical scanout, Tegra hardware performance, or Clarity compatibility. A separate existing Clarity decoder-capacity probe reported 28/30 800×480 frames from each of two NVIDIA decoders at 15 fps, with CarPlay disconnected and small test Surfaces; that is not proof of this receiver/provider/Display 1 path and does not clear this result. No archive collection is needed for this offline question; the physical aperture, exact factory page/warning/camera behavior and supported initialized-JMCS owner interface remain unknown. `safeForHonda() == false`; accepted version remains `0.0.1.16`. Next, compare the 800×480 primary Surface/decoder configuration with the prior decoder-capacity probe, then rerun only a focused lab workload. Preserve the separate owner/safety and supported-JMCS integration gates.

## Experiment record

`QUESTION →` Realistic API17 ARM output through existing ClarityLink path?

`METHOD →` Synthetic 30 fps profiles; guarded API17 ARM guest; six access units per stream; temporary install and cleanup.

`OBSERVATION →` Build and generator test pass; secondary 640×400 emits one Surface output; primary 800×480 emits none; timed qualification is not reached.

`CONCLUSION →` Partial secondary-only decoder evidence; high-resolution dual-display qualification fails; no vehicle or Tegra conclusion.

`NEXT ACTION →` Diagnose primary output in the disposable lab, then repeat the focused test.

## One-time full-source port checkpoint

Date: 2026-12-14. Branch: `codex/cl-t111-clarity-output-optimization`.

`QUESTION →` Can CivicAltScreen's full source layout be adapted to the archived Clarity target and compile for offline review, while keeping Clarity-only runtime assumptions disabled until measured?

`METHOD →` With the owner's one-time scope override, copied source revision `4d1bb75508142f1fbaed76ca6445208072f3cb56` into a branch-local third-party directory. Replaced Civic's hard-coded JMCS offsets with a build-time symbol resolver that requires the archived Clarity JMCS path and expected SHA-256. Adapted package/callback names using the archived Clarity `externaldisplay` and `carplayapservice` artifacts; retained runtime-configurable pages 0x3c/0x3d and used an 800×480 logical profile. Made the display profile disabled by default and require measured physical size, frame rate, safe area, and display ownership inputs. Disabled raw-frame dumps and TCP previews. Added deploy-time confirmation gates, preserved-stock hash checks and backup/restore flows; these scripts were inspected but not executed. Built the native ARMv7 hook and API17 Xposed APK/UI jar against local archived artifacts. Ran the synthetic `/info` generator smoke for valid-primary preservation and missing-primary rejection. Rebuilt and reran the existing disposable API17 media qualification after changing its requested primary host to 800×480 and hiding the ActionBar.

`OBSERVATION →` Final native ARMv7 and API17 Xposed builds succeeded. The SETUP binary plist advertises both `altScreen` and `viewAreas`. The generator preserved an existing primary descriptor and rejected an input without a primary display. Archived artifacts support the Clarity function symbols, CarPlay service callbacks, and navigation/compass page IDs used by the port. The R7C2 emulator rerun still failed: six secondary 640×400 access units produced one Surface submission and six primary 800×480 access units produced zero. The test did not reach a timed run. The broader repository suite passed (2,927 tests, 43 skipped, 68 subtests); self-locator and simulator checks passed. No live receiver, phone, vehicle, or physical output was exercised.

`CONCLUSION →` This is a compiling source adaptation and a falsifiable offline experiment, not a working Clarity port. The receiver's supported initialized-session ownership path, actual Clarity `/info` display descriptor, measured Type111 aperture/safe area, concurrent real Type110/Type111 decode, genuine iPhone negotiation, factory display ownership, warning precedence, and restoration are not established. The profile remains disabled and `safeForHonda() == false`. The one-time authorization applies only to offline source work. The owner reports author permission, but the exact public redistribution terms have not been reviewed; do not publish this source tree until confirmed.

`NEXT ACTION →` Keep this branch local while the source grant terms are verified. For any later Clarity runtime qualification, first collect display geometry and a session-backed primary `/info` descriptor through a separately approved stationary session; then review callback/ownership evidence and recovery before deciding whether a live test is justified. Do not deploy the current profile.
