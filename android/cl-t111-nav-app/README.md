# Navigation Surface lifecycle · Issue #219

The disabled API 17 candidate uses a Presentation, a borrowed SurfaceView Surface and the shared H.264 decoder. There is no bundled media source. The display profile remains provisional. The app requests no permissions and remains unqualified for deployment.

## Adapter contract

Begin with validated Annex-B configuration and a strictly increasing generation. Read the generation again after each Surface change. The value is a high-water mark, including after withdrawal. It does not signal decoder readiness. Keep each frame tagged with its original generation. Never relabel stale frames.

The session closes intake immediately on replacement, loss, failure or withdrawal. Only successful startup for the current generation opens intake. STALE_GENERATION includes pending or unavailable output. Resume with a fresh IDR after startup. A failed decoder needs a replacement Surface or a new stream. A codec call already underway can finish while release waits on the worker. Withdrawal cannot retract an output already submitted.

## Offline check

Run tools/test_cl_t111_nav_app.sh with Java 17 and FFmpeg, then tools/build_cl_t111_nav_app.sh with the API 17 SDK. Host tests vary completion order against the production stream gate and real encoded fixture frames. They do not run Android callbacks or a hardware codec.

## Hardware qualification still required

- On a representative ARMv7 bench, establish public secondary-display eligibility and check actual dimensions, cropping, visibility, refresh and rotation. Reject ambiguous displays.
- Measure first visible frame, sustained cadence, dropped frames and latency alone and with concurrent video. Record CPU, memory and thermal behavior under sustained load.
- Exercise loss during startup and decode, withdrawal, reconnect, display removal, shutdown and process restart. Measure time to release, retained resources and any stale visible output. Confirm fresh sync before recovery.
- Independently verify authorized input, factory display continuity, warning priority and restoration before considering deployment. No vehicle session is authorized. safeForHonda() remains false.
