# Owner observation of factory display continuity

**Prepared only. No live session has been approved or started.** This procedure is for the owner. It requires no root, installation, restart, network discovery, vehicle controls or changes to display ownership.

## Optional aperture observation for separate review

Only if the archive lacks matched views and the owner approves a stationary visual scope, compare ordinary factory navigation visible and inactive in Park with parking brake applied. Use the same fixed bezel landmarks and an external scale clear of the controls. Record visible width, height and offset with uncertainty in the private observation log. Skip if unavailable without driving or obstructing the display. Check the ordinary version screen only if the archived identity is in doubt. No root or software changes. Stop on any discrepancy or abnormal behavior.

A stable opening can constrain physical clipping once matched to logical landmarks. A changing opening requires page-specific bounds. Neither establishes pixel mapping by itself. Record only naturally observed priority changes. Do not provoke warnings or camera activation. Leave decoder coexistence, independent restoration and recovery qualification for separate review. Normal return to the original page is the expected outcome.

## Decision and scope

Archived startup, idle, connected and disconnected records, the September system inventory, Campaign 40E and the December production baseline already cover platform identity, factory components and two logical displays. Those facts do not establish an uninterrupted, owner-observed sequence with matching checkpoints. First check for such a sequence in the private archive. If it already answers the question, skip collection. No repeat binary pull, hardware inventory, process dump, logcat, screenshot or service scan is needed.

The question is whether the normal display set changes or factory content fails to return across one connection. A change would require rechecking display lifetime assumptions before any later presentation work. Stable display IDs alone cannot establish ownership, composition order or independent video.

Before use, review this exact scope, the previously authorized endpoint and power state. Agree the factory head unit will be on under ordinary stationary operation. The owner must be present, parked in Park with parking brake applied, normal factory displays and no abnormal warnings. Arrange the Mac and existing authorized connection without changing CarPlay routing. If the same transport cannot remain available, omit ADB throughout. Never change transports during the session.

Ask once for this experiment **“Is the Honda ready for this experiment?”** YES confirms the reviewed conditions. NOT YET means wait. CANCEL ends the experiment. No command or connection before YES. Do not run while driving. A separate technical review is required before using any new diagnostic command.

## Checkpoints

Record the time and both screens' ordinary visible state at each checkpoint, without names, routes or notifications. Use the next normal startup only. Never cycle power to recreate it.

| ID | Owner action and expected observation | Decision if different |
|---|---|---|
| A | Observe normal startup visually. Note when ordinary factory content first appears. No ADB during startup. | Distinguish startup delay from a connection-related transition. Abort if abnormal. |
| B | With CarPlay disconnected, note the idle center and cluster presentation. Optional display summary establishes the same-session reference. | If the reference is abnormal stop, without proceeding to C. |
| C | Connect the iPhone normally once. Note whether factory CarPlay appears and both displays continue normally. Optional summary tests whether the logical set changes. | A changed set requires re-enumeration analysis. A blank or unresponsive display ends testing. |
| D | Disconnect normally once. Note restoration and elapsed time. Compare the optional summary with B. | A persistent discrepancy requires offline review before further testing. |
| E, optional | Only if factory navigation is already active during ordinary use, compare the visible navigation region with the inactive observation. No new route, warning or camera trigger. | A changed region informs later aperture review only. Skip if no natural comparison. |

## Optional read-only summary and private record

Use a local Bash shell on the Mac. Begin with the exact previously approved ADB serial and expected device product from the private binding record. Never guess either value. Without an exact binding perform visual observations only. No scanning, pairing, privilege escalation or alternate endpoint. The product check verifies binding, not a new inventory. Each display query can wake ordinary diagnostic services and create transient logs. No file is written to the vehicle by these commands.

```bash
umask 077
studio="/Volumes/ClarityLink USB Drive/ClarityLinkStudio"
archive="$studio/research-private/CL-T111-FACTORY-DIAG-01"
test -d "$archive" && session=$(mktemp -d "$archive/continuity-XXXXXXXX") || exit 1
printf '%s\n' "$session"
printf 'UTC\tcheckpoint\tcondition\tpurpose\tfirmware\tmethod\tartifact\tfinding\tdecision\n' > "$session/observations.tsv"
```

After YES, use the following function only for the optional B, C and D summaries. Set APPROVED_SERIAL and EXPECTED_PRODUCT locally from the private record. Run `observe B`, `observe C` and `observe D` separately at their respective checkpoints. Stop on any failure. The function retains only counts and logical display IDs. It creates no raw dump.

```bash
observe() (
  set -euo pipefail
  case "$1" in B|C|D) ;; *) exit 2 ;; esac
  test ! -e "$session/SHA256SUMS" || exit 1
  adb_bin="$studio/tool-cache/android-sdk/platform-tools/adb"
  target="${APPROVED_SERIAL:?missing private binding}"
  test "$("$adb_bin" -s "$target" get-serialno)" = "$target" || exit 1
  product=$("$adb_bin" -s "$target" shell getprop ro.product.device | tr -d '\r') || exit 1
  test -n "$product" && test "$product" = "${EXPECTED_PRODUCT:?missing expected product}" || exit 1
  set -C
  out="$session/$1.txt"
  date -u '+%Y-%m-%dT%H:%M:%SZ' > "$out" || exit 1
  "$adb_bin" -s "$target" shell dumpsys display | tr -d '\r' |
    awk '/^[[:space:]]*Display Devices: size=[0-9]+$/ {print; counts++}
         /^[[:space:]]*mDisplayId=[0-9]+$/ {print; ids++}
         END {if (counts != 1 || !ids) exit 1}' >> "$out" || exit 1
)
```

Append one row per checkpoint to observations.tsv with UTC date/time, condition, purpose, privately confirmed firmware reference, visual or display-summary method, artifact ID (session directory name plus checkpoint), finding and changed/unchanged decision. Mark skipped and incomplete observations explicitly. After the last observation or an abort, seal once on the Mac.

```bash
(cd "$session" && set -C && shasum -a 256 ./* > SHA256SUMS && shasum -a 256 -c SHA256SUMS)
```

Stop on identity mismatch, unexpected privilege prompt, transport loss, command error, abnormal warnings, unexpected vehicle behavior or owner concern. No retry, forced recovery or follow-on experiment. Leave factory controls to the owner. With normal displays and no abnormal conditions after D, ordinary owner power-off is appropriate. If abnormal, stop diagnostics and follow factory guidance before deciding on power-off. No software restoration is needed. Report the final condition and whether ordinary power-off was appropriate.

Keep identifiers, files, hashes and any incidental personal details private. Share only reviewed aggregate changes, restoration outcome, missing observations and their engineering consequence on the tracking issue. No raw uploads.
