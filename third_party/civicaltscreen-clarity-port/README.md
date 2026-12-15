# CivicAltScreen Clarity feasibility port

This is a one-time, offline port of [CivicAltScreen by carl0sra1n](https://github.com/carl0sra1n/CivicAltScreen), pinned at `4d1bb75508142f1fbaed76ca6445208072f3cb56`, for Clarity platform qualification. Original implementation and author attribution are retained. The owner confirms the author's grant permits public redistribution of modified source with attribution.

## Target and adaptation

Target: archived 2018 Clarity Touring HMCTRT, JMCS firmware `1.F1A2.45`, Android 4.2.2/API 17, ARMv7. The Clarity JMCS function symbols are resolved from the exact archived ELF at build time. The generated symbol header and expected binary fingerprint are ignored local outputs, so no firmware-derived offsets or binary are committed.

The Civic 800×480 primary / 584×192 cluster assumption is not reused. Clarity logical displays are 800×480, while the physical Type111 aperture and safe area remain unmeasured. The info generator therefore requires explicit geometry input; the Xposed view uses a separately validated Clarity profile. Navigation page IDs are ported from the matching archived Clarity ExternalDisplay class and remain runtime-configurable.

The display package is the Clarity `externaldisplay` service. Now Playing is adapted to the archived Clarity CarPlay service callbacks; metadata hooks that only exist in Civic `avapservice` are removed. The rest of Civic's rendering, MediaCodec, page visibility, socket, disconnect, dongle bypass and recovery paths are retained for offline qualification.

## Local build

Set `CLARITY_JMCS` to the already archived Clarity ELF and `CLARITY_JMCS_SHA256` to the independently verified digest from the private archive index. Then run `native/build.sh` and `xposed/build.sh` with the API 17 SDK and ARMv7 NDK configured. Build output is local and ignored.

The deployment and persistence scripts are included for source-completeness review only. They are not part of the emulator test and must not be run as part of this feasibility checkpoint. No live receiver, vehicle, or iPhone test is authorized here.

## Status

Initial API17 ARM emulator qualification still fails: six 800×480 primary access units produce zero Type110 Surface submissions while six 640×400 secondary units produce one Type111 submission. Changing the test Activity host to 800×480 and hiding its ActionBar did not clear the failure. This result is not physical Clarity or Tegra evidence.

See `OWNER-OVERRIDE.md` for the one-time scope and [the ClarityLink qualification report](../../step-reports/CL-T111-CIVIC-QUALIFICATION.md) for measured evidence.
