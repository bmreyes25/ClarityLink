# CivicAltScreen → Clarity compatibility record

Upstream: `carl0sra1n/CivicAltScreen` e6d3332 (local copy `../CivicAltScreen`).
Target: 2018 Clarity PHEV Touring, MY16ADA, firmware **1.F1A2.45**, jmcs SHA-256
`cbc7ba88…851c232`. Every change below cites the evidence that made it necessary.
"Unchanged" means the Clarity evidence showed no difference.

## Confirmed differences (evidence → change)

| Area | Civic 1.F186.69 | Clarity 1.F1A2.45 (evidence) | Change |
|---|---|---|---|
| `AirPlay_DeriveAESKeySHA512ForScreen` | `0x2822a0` | `0x288d19` symtab (`llvm-readelf -s` on the stock jmcs) | `OFF_DERIVE_SCREEN 0x288d18` |
| `AES_CTR_Init` / `AES_CTR_Update` | `0x286f3d` / `0x286f65` | `0x28d9b5` / `0x28d9dd` | offsets updated |
| Civic offsets on Clarity jmcs | — | land mid-function (bytes `43ec312b…` at 0x2822a0) | runtime **firmware guard**: 8 prologue bytes per function checked; mismatch ⇒ hook stays passive, stock one-screen CarPlay |
| Function signatures | — | DWARF matches upstream typedefs (master, len, uint64 id, key, iv); `AES_CTR_Context` = 0x119 bytes < 512-byte buffer | none |
| Patch site | — | derive entry 4-byte aligned, first 8 bytes = `push.w`, `mov`, `ldr r7,[pc]` (restored before call, never relocated) | none |
| ELF layout | — | first PT_LOAD R+X at vaddr 0 / offset 0 ⇒ base = mapping start | base lookup now requires the offset-0 r-xp mapping of `/jmcs` or `/jmcs.real` and scans all of `/proc/self/maps` |
| RTSP port | 5000/7000 | `jmcs` listens on `[::]:5000`, iPhone on IPv6 link-local (a private runtime capture) | none |
| Main screen UUID | `e5f7a68d-…150b` | same string in Clarity jmcs | none |
| Live HID UUID patch | placeholders = Civic author's captured UUIDs | a Clarity capture never contains them ⇒ touch would bind to stale UUIDs | `gen_info_override.py` swaps the capture's session UUIDs for the placeholders in hook.c's scan order; round-trip test runs hook.c's own C function |
| Nav page screen IDs | 0x3c/0x3d (60/61) | `ContentsTurnByTurnBase$MainScreenControl.showMainScreen`: compass 60/77, turn-by-turn 61/78 | IDs 60, 61, 77, 78 |
| Nav page view | AbsoluteLayout | layouts `mm_51_05_01_1/2` root `AbsoluteLayout` (factory APK, aapt2) | none |
| Nav page size | — | children span ~584×215; Honda Hack casting view 584×191 at y=24 | map default 584×192 at y=20, configurable |
| Track and feedback popups | suppressed while the map shows | Clarity's `requestStrgSwEventFb` also carries volume and source feedback (`ContentsManager` ~2400–2460) | **not hooked**: all factory feedback left alone |
| Xposed loader | Honda Hack | Clarity XposedBridge loads `/data/app/cn.autohack.{hondahack,coolui}-{1,2}.apk`, `assets/xposed_init`, calls `initZygote` | package stays `cn.autohack.coolui`; deploy backs up an existing one |
| Xposed API | stubs | `hookMethod` returns `XC_MethodHook$Unhook`; `MethodHookParam.hasThrowable/setResult` exist | stubs unchanged |
| externaldisplay permissions | — | `SYSTEM_ALERT_WINDOW` granted, own app UID (not system) | socket peer check uses that UID |
| `install-recovery2.sh` | stock-ish | Honda Hack USB recovery loop (`/mnt/usbdrive{1,2}/recovery.sh`) | persistence inserts after the shebang only and verifies the loop is preserved; `src/recovery/recovery.sh` added |
| busybox | `/system/xbin/busybox` | present, has `sha256sum`, `pidof`, `killall`, `wget` | preflight checks jmcs SHA-256 on the unit |
| Cluster compositing | MCU draws gauges and warnings over the HU video (carl0sra1n, Civic) | owner states Clarity warnings and instruments always take priority; to be confirmed in Stage 1b | none |
| Display 1 physical | 112×37 mm | EDID 174 mm / 800 px ⇒ 584×192 = 127×42 mm | generator default |
| Dual decode | 60 fps reported | 28/30 frames per decoder with CarPlay **disconnected** only | cluster `maxFPS` default 30 (`--fps 60` available); main display untouched by default |
| Toolchain | Homebrew NDK/SDK | NDK r23c, build-tools 36.x, `android-17.jar` (via `ANDROID_SDK_ROOT`); NDK wrapper scripts break on paths with spaces | clang called with `--target`; imports checked against the Clarity's own libc/libdl |

## Protocol behaviour checked in the Ghidra project (2026-12-17)

Read-only headless run of `tests/ghidra/ClarityLinkAudit.java` on a copy of
a private copy of the jmcs Ghidra project (the live project was open in Ghidra). Output:
a private audit folder (`audit.txt`, `decompiled.c`; not published). Ghidra image base is
+0x10000 relative to the file offsets used in hook.c.

| hook.c assumption | Clarity jmcs (Ghidra/DWARF) | Result |
|---|---|---|
| RTSP control I/O goes through interposed `accept`/`read`/`recv`/`write`/`writev` | `_HTTPServerAcceptConnection`→`accept`; `SocketReadHTTPHeader`/`SocketReadData`→`read`; `NetSocket_ReadInternal`→`recv`; `SocketWriteData`→`writev`. `recvmsg`/`recvfrom`/`sendto` only in UDP, timing, audio and DNS paths | holds |
| Control channel is plaintext at the socket | no ChaCha20/Poly1305 code in the binary | holds |
| Master key is captured via `AirPlay_DeriveAESKeySHA512ForScreen` | only caller: `AirPlayReceiverSessionSetup` (main-screen setup) | holds |
| Type111 frames: 128-byte header, LE `bodySize`@0, `opcode`@4, opcode 0 AES-CTR encrypted, one context per session | `AirPlayScreenHeader` (DWARF) is 0x80 bytes: bodySize@0, opcode@4, smallParam@5, params@8. `AirPlayReceiverSessionScreen_ProcessFrames` decrypts only opcode 0 with a single `aesContext` | holds |
| suggestUI: stock answers 422 | `_connectionHandleMessage` `/command`: a control error gives `kHTTPStatus_UnprocessableEntity` | holds |
| Fake reply header `Server: AirTunes/210.81` | Clarity jmcs version string `210.81` | holds |
| SETUP type 111 gets a 200 status that the hook can re-body | unsupported stream types (≥100, ≠110) are logged and skipped, with no error | holds |
| Session SETUP reply: ports taken by **position** after `"timingPort"` | reply dict is exactly {timingPort, eventPort}; serialized order depends on CFLite hashing | **fixed**: ports read by key with a bounds-checked bplist reader; override only if the dict has exactly those 2 keys |
| Type111 `streamConnectionID` found by heuristic | the iPhone's request carries `streams[0].streamConnectionID` | **fixed**: read by key (including CF's 128-bit form); upstream heuristic kept as fallback and logged |

## File map (all 25 upstream files)

| Upstream | Port | Status |
|---|---|---|
| `src/native/hook.c` | `src/native/hook.c` | adapted (offsets, firmware guard, base lookup, no RTSP logging, no SETUP dumps, debug viewers removed, 50111 peer check, key wiping, `@cp_s111` peer check, log cap) |
| `src/native/build.sh` | `src/native/build.sh` | adapted (USB toolchain, `-Werror`) |
| `src/xposed/AndroidManifest.xml` | same | adapted (description, version) |
| `src/xposed/assets/xposed_init` | same | unchanged class name (`dev.autohack.cluster111.Cluster111Hook`) |
| `src/xposed/assets/carplay_logo.png` | — | omitted (music player) |
| `src/xposed/build.sh` | same | adapted (API 17 jar, no UI jar) |
| `src/xposed/api/**` (5 stubs) | same | unchanged (verified against Clarity XposedBridge) |
| `src/xposed/src/dev/autohack/cluster111/Cluster111Hook.java` | same path | adapted: one file with nested classes like upstream (854 lines; kept as one file to match the upstream layout). Music, steering menu, DexClassLoader and popup suppression removed. Clarity screen IDs, factory page hidden only while frames render. |
| `NowPlayingTracker.java` | — | omitted (music player) |
| `OverlayRenderer.java` | `EdgeFadeView` | only the edge fades kept |
| `src/scripts/np_style.cfg` | same | map placement keys only (`mapX/mapY/mapWidth/mapHeight/fadeH/sideFadeW`) |
| `src/scripts/gen_info_override.py` | same | adapted (Clarity defaults, validation, UUID placeholders) |
| `src/scripts/deploy.sh` | same | adapted (preflight, adb push, coolui backup) |
| `src/scripts/jmcs_wrapper.sh` | same | adapted (kill switch, missing-lib fallback) |
| `src/scripts/enable_jmcs_hook.sh` | same | adapted (preflight) |
| `src/scripts/restore_stock.sh` | same | adapted (`--remove-persistence`, `--uninstall-module`) |
| `src/scripts/install_boot_persistence.sh` | same | adapted (Honda Hack recovery loop preserved) |
| `README.md` | `README.md` | rewritten for the Clarity |
| `docs/images/*.png` | — | omitted (Civic photos) |
| `.gitignore` | same | unchanged |

No Gradle build or layout resources exist upstream (shell builds; windows placed in code), so none were needed.

## Behaviour that differs on purpose

- The factory nav page is left alone unless a Type111 frame has actually rendered (upstream always hid it because its Now Playing view replaced it).
- No factory popup, volume or steering-switch feedback is suppressed.
- No RTSP or plist content is logged. The only dump is a one-time `/info` capture until an override exists. Decrypted-video TCP viewers and the `.h264` dump are removed.
- Port 50111 accepts only the control connection's peer. Derived keys are wiped after use and the master key at disconnect.
- Log and dump files are `0600`.

## Not established (needs the car)

Peer acceptance of `altScreen`/`viewAreas` by your iOS version on this receiver; the iPhone actually opening stream 111; jmcs runtime mapping permissions allowing `mprotect` RWX (research gap G7); the HID UUID order in a real Clarity `/info` (the generator will refuse ambiguous input); decoder coexistence with active Type110; physical position/crop of the 584×192 window on the cluster; warning-overlay precedence over a `TYPE_SYSTEM_OVERLAY` window.
