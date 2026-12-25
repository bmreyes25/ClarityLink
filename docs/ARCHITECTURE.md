# Architecture

## Data path

```
iPhone ──USB CarPlay──► stock jmcs, started via a bind-mounted wrapper with LD_PRELOAD=libcp_p2.so
                         │ src/native/hook.c
                         │  • SETUP reply: enabledFeatures [altScreen, viewAreas] (ports read from jmcs's reply by key)
                         │  • GET /info: adds displays[1] 584x192@30 (initialURL maps:/car/instrumentcluster/map),
                         │    live HID UUIDs patched in
                         │  • SETUP type 111: dataPort 50111 (listener accepts only the CarPlay peer)
                         │  • master key captured by an inline hook on AirPlay_DeriveAESKeySHA512ForScreen;
                         │    jmcs's own derive + AES_CTR_Init/Update decrypt the Type111 frames
                         ▼
          abstract socket @cp_s111   [u32 BE length][u8 isConfig][Annex-B NAL unit]
                         │ (peer: root or the externaldisplay app's uid)
                         ▼
 Xposed module in com.mitsubishielectric.ada.app.externaldisplay (package cn.autohack.coolui)
   • hooks MainScreenControl.showMainScreenCommon for nav screens 60/77 (compass) and 61/78 (turn-by-turn)
   • TYPE_SYSTEM_OVERLAY SurfaceView 584×192 at y=20 plus an edge-fade window (src/scripts/np_style.cfg)
   • MediaCodec hardware decode at normal priority; paused while a factory camera view is shown
   • hides the factory nav page content only while frames render, and restores it afterwards
   • hides the factory voice prompt during CarPlay Siri (suppressSiriPrompt)
```

## Components

| Part | Runs in | Role |
|---|---|---|
| `src/native/hook.c` → `libcp_p2.so` | jmcs (root) | Negotiation, decryption, framing to `@cp_s111` |
| `src/native/iap2_fix.c` (same library) | jmcs (root) | Patches a factory crash in the music library code at jmcs start |
| `src/scripts/jmcs_launcher.sh` | init, as `/system/bin/jmcs` (boot persistence) | Execs the wrapper, or `/system/bin/jmcs.stock` when switched off |
| `src/scripts/jmcs_wrapper.sh` | started by the launcher, or bind-mounted over `/system/bin/jmcs` | Starts `/data/local/tmp/jmcs.real` with the hook; honors `/data/local/tmp/cp_disable` |
| `src/xposed/…/Cluster111Hook.java` | externaldisplay app | Windows, decoder, page tracking, Siri prompt |
| `src/scripts/*.sh` | development machine | Preflight, deploy, enable, restore |
| `src/scripts/gen_info_override.py` | development machine | Builds the extended `/info` from the captured stock one |
| `eval/` | development machine and head unit | Synthetic-video rendering test without jmcs |

## Safety mechanisms

- **Firmware guard:** before patching, the hook compares 8 bytes at each of the three jmcs functions with the known
  1.F1A2.45 build; on a mismatch it stays passive and CarPlay runs stock.
- **Preflight:** every script checks `ro.build.id` and the jmcs SHA-256 before changing anything.
- **In-memory unless persisted:** the bind mount and preloaded hook disappear on a real reboot. Boot persistence
  (`install_boot_persistence.sh`) replaces `/system/bin/jmcs` with a launcher so the hook loads at boot without
  restarting jmcs; the stock binary stays beside it as `jmcs.stock`.

## Files on the head unit

`/data/local/tmp/`: `jmcs.real`, `libcp_p2.so`, `jmcs_p2_wrapper.sh`, `np_style.cfg`, `cp_info_override.bin`,
`cp_info_orig.bin` (one-time capture), `cp_p2.log` (events only). Module log:
`/data/data/com.mitsubishielectric.ada.app.externaldisplay/files/cluster111.log`.
