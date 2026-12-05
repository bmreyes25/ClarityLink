# CL-T111-JMCS-DIRECT-40 — Factory JMCS integration feasibility

## Result

The preserved Honda `jmcs` binary already implements its Type110 screen object and media-stream path, but the examined build registers one configured `gMainScreen`, builds `/info` from that primary screen, and handles Type110 in Control SETUP while treating unknown stream types as unsupported. No supported Type111 capability agreement, second listener/security path, ClarityLink handoff, or external decoded-frame endpoint was found. This is a receiver modification task, not a missing generic decoder task.

**Decision:** do not change or compile a receiver-facing component yet. An additive preload would need a persistent boot-configuration change and would collide with Honda's singleton screen callback/registration path; a modified `jmcs` can own the required multi-screen negotiation and lifecycle, but requires substantial native changes plus an independently proven recovery route. Neither path is deployable or safe to test on the unit with current evidence. The stock executable and proxy remain untouched. `safeForHonda() == false` and production Type111 authorization remains fail-closed.

## 1. Original receiver and startup facts

The private preserved system copy and the comparative firmware copy were hashed during the investigation. The Clarity binary is an ARM EABI5 32-bit `ET_DYN` executable using `/system/bin/linker`, with DWARF/debug information and symbols. It dynamically depends on Android media/gui/binder libraries and `libcarplay_proxy.so`. Private SHA-256 and tool output are retained under the USB `research-private/CL-T111-JMCS-DIRECT-40/` directory; the expected recorded JMCS hash is `cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232`, and the proxy matches its recorded hash `dc8bc5c19cf32a8e7edcc14c1d80e78bb96ca6ccc434229349c74590136bef66`.

The earlier `jmcs-load-seam-audit.md` says the init service source was missing. That statement is superseded by the recovered ramdisk evidence in [Step 41C](../step-reports/41c-jmcs-init-service.md): `/init.vcm30t30.rc` declares `service jmcs /system/bin/jmcs`, `class main`, `user root`, `group root`. The service has no `disabled`, `oneshot`, `onrestart`, or `setenv LD_PRELOAD`; `init.rc` starts `class main` and sets `LD_LIBRARY_PATH`, not `LD_PRELOAD`. Android 4.2.2 init recognizes per-service `setenv`, so a preload is syntactically possible after a persistent ramdisk edit. That does **not** establish a safe in-process load/registration seam or make such a change reversible. No plugin registry, optional `DT_NEEDED` slot, wrapper invocation, or existing runtime module loader is established.

### Root/file-transfer boundary

The preserved Mitsubishi `FileManager.apk` and paired `FileManager.odex` were inspected offline. The app is `com.mitsubishielectric.ada.app.filemanager`; its manifest requests `READ_EXTERNAL_STORAGE` and the Mitsubishi `VEHICLE_RW` permission, but declares no root identity or general system-write permission. Its recovered `UsbDeviceAccessor` obtains the USB mount path and lists its files; the class marks `.apk` files for package handling. The ODEX extraction/JADX pass returned decode errors for some methods; no visible root shell, `su`, remount, or arbitrary system-copy path was found in the recovered classes. It is evidence of an ordinary USB file browser, not a root file editor or restoration tool. The historical privileged acquisition used an installed `su` path, but that does not establish a zero-write procedure or authorize using it to alter receiver files.

FAT32 USB and previously authorized read-only acquisition demonstrate that archives can be transferred to USB. They do not prove safe write access to `/system`, boot partitions, or restoration. Do not use the file browser or USB as a substitute for a reviewed installer/recovery path.

## 2. Actual screen and stream responsibilities

Static symbol and call-path review of the exact binary, correlated with the existing `/info` and Control SETUP audits, found:

| JMCS element | Observed responsibility | Integration consequence |
|---|---|---|
| `mc_carplay_app_init` / `screen_add_props` | Construct and configure `gMainScreen`, then register it through the screen API. | Stock initialization is for the main display; the presence of a generic screen array does not mean a second display is configured. |
| `ScreenCreate`, `ScreenRegister`, `ScreenCopyMain` | Create/register the screen object and retrieve the current main-screen descriptor. | The inspected callback table is singleton; a second registration replaces or conflicts with stock screen behavior. |
| `AirPlayReceiverSessionScreen_CopyDisplaysInfo` | Copies the `ScreenCopyMain` properties into the display-information response. | The stock `/info` path supplies one primary screen descriptor. It does not establish Type111/alt-screen advertisement. |
| `AirPlayReceiverSessionSetup` and existing Control SETUP dispatch | Create the primary receiver session and process the known Type110 stream configuration. The existing audit records the unsupported/default branch for unknown types. | A Type111 entry is not given a verified response, listener, independent stream identity, security/key state, or decoder lifecycle. |
| `AirPlayReceiverSessionScreen_Setup`, `...ProcessFrames`, `ScreenStreamCreate/Start/ProcessData/Stop`, `_UpdateStreams`, `_AddResponseStream` | Configure and process the supported screen-stream path and its response/lifecycle. | These are useful implementation evidence, but not proof that the stock pipeline accepts an additional stream. No call path into ClarityLink is present. |
| `mc_carplay_proxy_screen_register/unregister` | Existing native proxy callback boundary used by JMCS. | Prior audit found a singleton registration slot; taking it over risks the factory Type110 screen path and does not add Type111 SETUP handling. |

The primary screen settings and screen object are not enough to identify a supported feature bit or Type111 schema. The Honda firmware evidence does not establish `altScreen`, `extendedFeatures`, `enabledFeatures`, a second display UUID/role, a separate authenticated stream, or a ClarityLink media sink. Do not implement “advertise another display” as if it completed stream handling.

## 3. Architecture comparison (behavior-level only)

- **[ChairPlay](https://github.com/NumberOneBot/ChairPlay) / [DiPlay](https://github.com/shihabal3amri/DiPlay):** these are independent receiver applications, with ChairPlay based on DiPlay/xcertplay. They start and own their own receiver sessions; they are not documented plugins for an already-running Honda JMCS. DiPlay's public release packaging documents an experimental accessory identity. ClarityLink will not copy or reuse that identity or treat it as production authorization.
- **[LIVI](https://github.com/f-io/LIVI):** implements its own accessory-side session and cluster-video lifecycle. Its project documentation describes an MFi coprocessor as a normal authentication route and states that it neither ships nor bypasses that hardware. This is useful behavior-level evidence for legitimate authentication and independent stream/lifecycle ownership; it does not expose a drop-in Honda/JMCS adapter.
- **[carlink_linux](https://github.com/lvalen91/carlink_linux/blob/main/docs/CARPLAY_CAPABILITIES.md):** its public capability map explicitly separates a secondary display descriptor/`altScreen` feature, stream-111 `VideoConfig`/`VideoFrame` handling, stream lifecycle/control, and per-display geometry. That confirms the missing work is a complete agreement + second stream path, not a capability bit alone. Its iOS-27 details and modern Linux/GStreamer environment are not an API17 Honda implementation.
- **[Audi/VW MHI2Q AltScreen](https://github.com/luka-dev/mib2q-carplay-rgi/blob/main/docs/altscreen-and-video/README.md):** the documented path uses a model-specific negotiation hook, a separate stream-111 receiver/worker, and an OMX renderer directed to a managed cluster plane. That is evidence that other OEM stacks require receiver, renderer, lifecycle, and panel contracts together. Its MIB2 loader/hook/plane assumptions cannot be transplanted to Honda.

No third-party implementation code was copied. No experimental accessory credentials were inspected or reused.

## 4. ClarityLink interface and Honda presentation

The existing ClarityLink persistent provider, `ReceiverGeneration`, JNI, MediaCodec and stream/display generations can own the *secondary* decoder lifecycle only after a trusted receiver boundary supplies the authenticated session identity, stream identity/generation, codec configuration, dimensions, timestamps, and owned H.264 access units. No such producer interface is established in the original JMCS. The provider cannot create that authority itself. A future boundary must be documented and versioned, bound to the stock session, fail closed, and leave Type110/audio/calls/Siri and factory control ownership in JMCS.

HondaHack remains evidence of the rendering path, not a supported integration API: it injects a regular Android `View` into `ExternalDisplayOutService`'s own main/interrupt window roots. The AP Binder service exposes control/status/navigation semantics, and the output service's `onBind` is null; neither is a frame/Surface endpoint. A primary-screen screenshot mirror is not suitable for independent Type111. Display 1 is known as a logical 800×480 Android output that contributes to navigation content; its physical navigation aperture/crop/safe area, warning precedence, per-page hide/restore semantics, and supported independent host lifecycle remain unknown.

## 5. Recovery state

Original boot, recovery, NOR, startup, system/vendor, and JMCS/proxy copies are preserved privately on USB. In this check, the original and verified backup copies of `boot.img`, `recovery.img`, and `nor-whole-device.img` had matching hashes. This demonstrates archive copy integrity only. It does not demonstrate restoring the exact vehicle, reconstructing every mounted partition/dependency, recovering if Android fails, a boot-independent recovery path, or an available manufacturer restoration procedure. No restore simulation, install payload, vehicle write, or boot test was run. Independent recovery remains **unproven**.

## 6. Next decisive evidence

No safe Honda receiver modification follows from the current evidence. A vehicle observation cannot establish a new Type111 path when the stock receiver does not advertise/accept the second stream; triggering one would first require a receiver change. Do not run such a test before a suitable independent recovery path and technical/safety review exist.

The highest-value next evidence is an authoritative, supported Mitsubishi/Honda receiver integration contract or source/build artifact that establishes: (1) the secondary-display feature agreement and Type111 response; (2) session-bound delivery of the independently authenticated secondary access units and codec configuration; (3) warning/status arbitration and the actual navigation viewport; and (4) the supported deploy/disable/restore procedure. If no OEM contract is available, the exact unit needs independently verified boot-independent recovery before any controlled native test is considered. A passive Type110-only read is lower value and does not answer these gaps.

## Storage and execution record

All private reverse-engineering outputs and extracted `FileManager` ODEX analysis are under the USB research-private root. Build/source code was not changed. The NDK inspection used `llvm-nm`, `llvm-dwarfdump`, and `llvm-objdump` with project output under USB. The initial REA Ghidra tool used a host `/var/folders` temporary location; the session was closed and its ephemeral project was removed. The existing host-user `Library/apktool/framework/1.apk` cache predates this work (mtime 2026-09-24) and was not modified; subsequent Java analysis was directed to the USB no-space alias. No new persistent internal-SSD project artifact was created intentionally.

`safeForHonda() == false`; `GENUINE_MEDIA_SOURCE_UNAVAILABLE`; no vehicle action or production authentication change was made.
