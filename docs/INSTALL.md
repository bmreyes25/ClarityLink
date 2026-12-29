# Installing ClarityLink on the Clarity head unit — staged and reversible

Read docs/COMPATIBILITY.md and docs/STABILITY.md first. Each stage changes one thing, has a check, and has its own undo.
**Don't start a stage until the previous one passed and its undo has worked at least once.**
Do all of this **parked**. Lab defaults: 584×192 map, 30 fps.

> **Never use `adb reboot` on this head unit.** It boots with a blank center screen (confirmed 2026-12-17, with and
> without the module). Wherever this guide says to reboot, power-cycle the car instead.

| Stage | What changes on the unit | Undo |
|---|---|---|
| 0 | Nothing (baseline and backups) | — |
| 1 | Xposed module installed (`cn.autohack.coolui`). jmcs untouched. Inert without a stream. | `adb uninstall` + power cycle |
| 1b | Rendering test: a synthetic H.264 clip played on the cluster by `eval/fixture_server`. No jmcs, CarPlay or keys. | ends by itself; nothing left behind |
| 2 | jmcs runs with the hook, via an in-memory bind mount | power cycle, `restore_stock.sh`, kill switch, or USB stick |
| 3 | Boot persistence: `/system/bin/jmcs` becomes a launcher, stock binary kept as `jmcs.stock` | `restore_stock.sh --remove-persistence`, kill switch, or USB stick |

Set these once per Terminal session:

```bash
cd ClarityLink                                   # your clone
export ANDROID_SDK_ROOT=/path/to/android-sdk     # build-tools, platform-tools, platforms/android-17, ndk/23.x
export JAVA_HOME=/path/to/jdk-17
export CLARITYLINK_PRIVATE_DIR="$HOME/.claritylink"   # signing key + /info captures, never committed
export ADB="$ANDROID_SDK_ROOT/platform-tools/adb"
export HU=<HU_IP>:5555                           # your head unit's adb address
```

`CLARITYLINK_PRIVATE_DIR` holds `module.keystore` (generated on the first build; keep it, because Android only
accepts module updates signed with the same key) and the `cp_info_*.bin` captures, which contain your unit's
MAC address, device ID and Bluetooth IDs.

## Stage 0 — baseline and backups (read-only on the unit)

On the Mac:

```bash
bash tests/run_all.sh
```

Must end with `ALL OFFLINE CHECKS PASSED`.

```bash
"$ADB" connect "$HU"
"$ADB" -s "$HU" shell getprop ro.build.id
"$ADB" -s "$HU" shell "su -c '/system/xbin/busybox sha256sum /system/bin/jmcs'"
"$ADB" -s "$HU" shell "mount | grep jmcs"
"$ADB" -s "$HU" shell "ls -l /data/app | grep autohack"
```

Expected results:

- build id `1.F1A2.45`;
- jmcs hash `cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232`;
- the `mount | grep jmcs` line prints nothing;
- `cn.autohack.hondahack-*.apk` listed. **Stop** if any of these differ.

If a `cn.autohack.coolui-1.apk` or `-2.apk` is listed, back it up (it is another add-on that this module would replace):

```bash
mkdir -p backups
"$ADB" -s "$HU" pull /data/app/cn.autohack.coolui-1.apk backups/coolui-1.apk
```

Use `-2` instead of `-1` if that's the file listed. Also note how the factory behaves now: the nav page on the cluster, the volume popup on the cluster, Door Open, and CarPlay on the center screen. That's your comparison.

USB recovery stick (optional): copy `src/recovery/recovery.sh` to the **root** of a FAT-formatted stick as `recovery.sh`. Don't insert it yet.

## Stage 1 — module only (jmcs untouched)

```bash
"$ADB" -s "$HU" install -r src/xposed/build/coolui-s111.apk
```

**Power-cycle the car:** turn it off, lock it, wait about 10 minutes, then start it. Confirm a real reboot with `"$ADB" -s "$HU" shell cat /proc/uptime` (first number should be a few hundred seconds at most): a short off period only puts the head unit in standby, and a new or updated module only loads on a real boot.

If install reports `INCONSISTENT_CERTIFICATES`, another coolui is installed. Back it up (Stage 0), then run `"$ADB" -s "$HU" uninstall cn.autohack.coolui` and install again.

After the unit boots, switch the cluster to its navigation page, then:

```bash
"$ADB" connect "$HU"
"$ADB" -s "$HU" shell "su -c 'cat /data/data/com.mitsubishielectric.ada.app.externaldisplay/files/cluster111.log'"
```

Expected:

- `externaldisplay attached`
- `hooked MainScreenControl.showMainScreenCommon`
- repeated `session ended: IOException …` lines. This is normal: there is no stream source in Stage 1.

**Check that the factory is unchanged:** nav page, volume popup, Door Open, CarPlay center screen. In Stage 1 nothing should look different. The module installs no factory popup or volume hooks.

**Undo Stage 1, and rehearse it now:**

```bash
"$ADB" -s "$HU" uninstall cn.autohack.coolui
```

**Power-cycle the car:** turn it off, lock it, wait about 10 minutes, then start it. Confirm a real reboot with `"$ADB" -s "$HU" shell cat /proc/uptime` (first number should be a few hundred seconds at most): a short off period only puts the head unit in standby, and a new or updated module only loads on a real boot.

If you backed up another coolui:

```bash
"$ADB" -s "$HU" install backups/coolui-1.apk
```

Then power-cycle again. Confirm with `ls -l /data/app | grep autohack` and by checking that the module log stops growing.

Optional: rehearse the USB stick. Reinstall the module, insert the stick, wait about 5 minutes after boot, then check the log and the package list:

```bash
"$ADB" -s "$HU" shell "su -c 'cat /data/local/tmp/clarityaltscreen-recovery.log'"
"$ADB" -s "$HU" shell "pm list packages | grep coolui"
```

The package list should print nothing. Then remove the stick; it runs on every boot. Your research note `platform/honda-root-path.md` treats this USB root path as off-limits for its collector campaign, so whether to use it is your call.

## Stage 1b — isolated rendering test (synthetic video, no jmcs)

This needs the Stage 1 module installed and jmcs untouched. The script refuses to run if the jmcs bind mount is present, and the fixture refuses if `@cp_s111` is already in use. It pushes `fixture_server` and a 70-second synthetic clip (ffmpeg `testsrc2`, 584×192 Constrained Baseline, 1 reference frame, IDR every 10 s) to `/data/local/tmp/cl_eval/`. It streams the clip in the hook's exact framing, collects the module log, and deletes its files from the unit afterwards.

1. Switch the cluster to its **navigation page**, then run:
   ```bash
   HU_ADDR="$HU" ./eval/run_render_eval.sh 60 30
   ```
   Look at the cluster: the moving test pattern should fill the 584×192 area, and the factory nav page should come back when the run ends. The script prints the rendered frame rate measured from the module log (expect about 30 fps) and whether the factory page was restored. Results are saved under `eval/results/<time>/`.
2. **Concurrency:** plug the iPhone in so factory CarPlay is running on the center screen, then run the same command again. This is two hardware decoders at 30 fps. Note the rate, any stutter on either screen, and heat.
3. **Page and warning behaviour, while a run is going:**
   - switch cluster pages away and back;
   - open a door to trigger Door Open;
   - change the volume.

   Factory content should stay visible and the map should hide and return with the page.
4. **Geometry:** photograph the cluster and compare it with `src/scripts/np_style.cfg`. Adjust `mapX`, `mapY`, `mapWidth` and `mapHeight` if needed, push the file, and rerun:
   ```bash
   "$ADB" -s "$HU" push src/scripts/np_style.cfg /data/local/tmp/np_style.cfg
   ```

Undo: nothing to undo. The fixture exits after the set time and closing the stream restores the factory page. If something looks wrong, a reboot clears all module state.

## Stage 2 — receiver hook, in memory only (parked)

Only after Stages 1 and 1b and the Stage 1 undo have passed.

```bash
HU_ADDR="$HU" src/scripts/deploy.sh
```

**Power-cycle the car:** turn it off, lock it, wait about 10 minutes, then start it. Confirm a real reboot with `"$ADB" -s "$HU" shell cat /proc/uptime` (first number should be a few hundred seconds at most): a short off period only puts the head unit in standby, and a new or updated module only loads on a real boot. Then:

```bash
HU_ADDR="$HU" src/scripts/enable_jmcs_hook.sh
```

`deploy.sh` checks the firmware and jmcs hash first, copies the stock jmcs to `/data/local/tmp/jmcs.real`, backs up any coolui, and bind-mounts the wrapper. The bind mount is in memory; the reboot clears it, which is why `enable_jmcs_hook.sh` runs after. Expect `svc=running`.

Plug the iPhone in and open CarPlay, then:

```bash
"$ADB" -s "$HU" shell "su -c 'cat /data/local/tmp/cp_p2.log'" | grep -E "firmware guard|hooked derive|staying passive"
```

You want `firmware guard: Clarity 1.F1A2.45 jmcs verified`. The log never contains packet contents. Check that center-screen CarPlay, touch, audio, Siri, calls and the wheel buttons all work. There is **no** map yet: without an override file the session stays single-screen. The derive function is still patched in memory for that session.

Capture the stock `/info` and look at the main screen's frame rate before choosing `--main-fps`. The hook writes `cp_info_orig.bin` only while no override exists:

```bash
"$ADB" -s "$HU" shell "su -c 'cp /data/local/tmp/cp_info_orig.bin /data/local/tmp/cp_info_pull.bin && chmod 644 /data/local/tmp/cp_info_pull.bin'"
"$ADB" -s "$HU" pull /data/local/tmp/cp_info_pull.bin "$CLARITYLINK_PRIVATE_DIR/cp_info_orig.bin"
"$ADB" -s "$HU" shell "su -c 'rm /data/local/tmp/cp_info_pull.bin'"
python3 -I -c "import plistlib; print(plistlib.load(open(os.path.expandvars('$CLARITYLINK_PRIVATE_DIR/cp_info_orig.bin'),'rb'))['displays'][0])"
```

Build the override with the defaults (cluster 584×192 @ 30, main untouched):

```bash
python3 src/scripts/gen_info_override.py --in "$CLARITYLINK_PRIVATE_DIR/cp_info_orig.bin" --out "$CLARITYLINK_PRIVATE_DIR/cp_info_override.bin"   # --view map-card adds the turn card
```

If you want 30 fps on both streams **and** the stock main value printed above is 60, add `--main-fps 30`. This changes factory Type110 negotiation. Delete the local `cp_info_orig.bin` once the override is built. Push the override and restart jmcs with the hook:

```bash
HU_ADDR="$HU" src/scripts/deploy.sh
```

Then work through the README "First-car-session checklist", parked. In `cp_p2.log`, look for these lines:

- `stream111 client connected`. If you see `rejected connection from non-CarPlay peer` instead, the iPhone used a different address for the data connection; report it.
- `frame0 … DECRYPT_OK`. If it says `DECRYPT_SUSPECT`, the key or offsets are wrong, so stop and power-cycle the car.

**Undo Stage 2 (any one of these):**

1. **Reboot the head unit.** The bind mount is gone afterwards. Confirm with `"$ADB" -s "$HU" shell "mount | grep jmcs"`, which should print nothing.
2. **Without a reboot:**
   ```bash
   HU_ADDR="$HU" src/scripts/restore_stock.sh
   ```
3. **Kill switch, which keeps the files but runs stock jmcs:**
   ```bash
   "$ADB" -s "$HU" shell "su -c 'touch /data/local/tmp/cp_disable'"
   HU_ADDR="$HU" src/scripts/restore_stock.sh
   ```
4. **The USB stick** (see Stage 1).

**Remove everything:**

```bash
HU_ADDR="$HU" src/scripts/restore_stock.sh --uninstall-module
"$ADB" -s "$HU" shell "su -c 'rm -f /data/local/tmp/libcp_p2.so /data/local/tmp/jmcs_p2_wrapper.sh /data/local/tmp/jmcs.real /data/local/tmp/coolui-s111.apk /data/local/tmp/np_style.cfg /data/local/tmp/cp_info_override.bin /data/local/tmp/cp_info_orig.bin /data/local/tmp/cp_p2.log /data/local/tmp/jmcs_p2.log /data/local/tmp/cl_conserve.sh /data/local/tmp/cl_conserve.list /data/local/tmp/cl_conserve.log /data/local/tmp/cl_conserve.boot /data/local/tmp/cp_suggestui_stock /data/local/tmp/cp_disable'"
```

**Power-cycle the car:** turn it off, lock it, wait about 10 minutes, then start it. Confirm a real reboot with `"$ADB" -s "$HU" shell cat /proc/uptime` (first number should be a few hundred seconds at most): a short off period only puts the head unit in standby, and a new or updated module only loads on a real boot.

Reinstall any backed-up coolui from `backups/` afterwards.

`cp_p2.log` holds events only, with no packet contents. Delete it after each session anyway.

## Stage 3 — boot persistence

Use it only after Stage 2 has worked for a while and its undo paths have been exercised. It runs on the reference car
since 2026-12-19.

- `src/scripts/install_boot_persistence.sh` installs `src/scripts/jmcs_launcher.sh` as `/system/bin/jmcs` and keeps the stock binary (hash verified) as `/system/bin/jmcs.stock`. init then starts jmcs with the hook from the first moment of boot; nothing restarts it later. Takes effect at the next real restart.
- It also removes the boot block that earlier versions put in `/system/etc/install-recovery2.sh` (that block killed jmcs mid-boot and caused the startup bug in `docs/STABILITY.md`). Honda Hack's USB loop is kept byte for byte, and the file is atomically replaced and hash-verified. A backup goes to `$CLARITYLINK_PRIVATE_DIR`.
- The launcher runs stock jmcs when `/data/local/tmp/cp_disable` exists, when `/dev/.cl_stock` exists (stock until the next boot, set by `restore_stock.sh`), or when a ClarityLink file is missing.
- `src/scripts/restore_stock.sh --remove-persistence` puts the stock binary back at `/system/bin/jmcs` and restores the original `install-recovery2.sh`.
- With the launcher installed, `deploy.sh` never restarts jmcs; updates load at the next real restart.
