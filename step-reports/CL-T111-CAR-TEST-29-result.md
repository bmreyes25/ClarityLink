# CL-T111-CAR-TEST-29 RESULT

## Collector

The fixed-profile collector is [cl_t111_car_test_29.py](../tools/honda-readonly-preflight/cl_t111_car_test_29.py). It reuses the existing `FixedAdb` legacy `adb shell` transport and the existing [diagnostic_results.py](../tools/honda-readonly-preflight/diagnostic_results.py) classifier. It does not alter the source-hash-pinned historical campaigns.

The profile uses one exact owner-supplied ADB serial and never enumerates devices. Its only target operations are `getprop` for a fixed identity/build property set, `id`, `ps`, `/system/xbin/busybox sha256sum /system/bin/jmcs`, `logcat -d -t 500`, `dumpsys window`, and `dumpsys activity services`. If only the BusyBox hash utility is missing or rejects its syntax, the collector makes one fixed `adb pull /system/bin/jmcs`, hashes that bounded temporary file on the Mac, and deletes it. It never persists the binary or raw diagnostic output.

Every operation has a 5–10 second timeout and an output cap (1 MiB per command; 512 KiB for `ps`); the collected stdout/stderr budget is 32 MiB and the optional temporary executable read is capped at 16 MiB. Original exit status, output sizes and hashes, and a sanitized failure class are retained. Permission, utility/syntax, interface, kernel, vendor/filesystem, and explicit SELinux AVC results remain distinct. Empty output is inconclusive. Permission or unavailable results are not retried in later states; an ADB disconnect, timeout, or cap stops the session.

## Fixed session scope and owner runbook

**Experiment:** CL-T111-CAR-TEST-29, one stationary, read-only observation of the already-installed 2018 Honda Clarity head unit.

**Target state and risk:** exact owner-selected head unit and already-authorized ADB endpoint; vehicle outdoors, stationary in Park, parking brake set, owner present, ON with READY absent and brake pedal not pressed, normal factory displays/audio and no abnormal warning. Expected effects are ADB reads and private Mac files. No `su`, `adb root`, device scan, alternate endpoint, settings change, app launch, warning trigger, process attach, receiver change or automatic shutdown/restart. Stop on identity mismatch, abnormal vehicle/display/audio/warning state, transport failure, timeout/output cap or unclear restoration. Restore with ordinary iPhone disconnect and owner check; ordinary vehicle power-off is appropriate only after normal factory operation is confirmed.

Before live use, this exact source/profile needs proportionate technical review and one current owner session approval. The collector then asks once for scope authorization and once **“Is the Honda ready for this experiment?”** Phase prompts only record normal connect/disconnect transitions. This preparation did not contact the vehicle. No session approval is being requested or consumed here.

1. On the Mac, use the already-established, owner-authorized ADB connection method and exact endpoint. Do not scan, create a new transport, or switch endpoints. If that existing endpoint is not already authorized and online, stop.
2. From the checkout, preview the fixed plan. Replace the placeholder with the exact private serial; the dry run does not look up ADB or contact the head unit:

   ```sh
   cd '/Volumes/ClarityLink USB Drive/ClarityLinkStudio/worktrees/cl-t111-honda-negotiation-21'
   python3 tools/honda-readonly-preflight/cl_t111_car_test_29.py \
     --serial '<exact-existing-ADB-serial>' --dry-run
   ```

3. After exact-scope review and current session authorization, start collection in an interactive Terminal:

   ```sh
   cd '/Volumes/ClarityLink USB Drive/ClarityLinkStudio/worktrees/cl-t111-honda-negotiation-21'
   python3 tools/honda-readonly-preflight/cl_t111_car_test_29.py \
     --serial '<exact-existing-ADB-serial>' --execute
   ```

   The tool verifies Android 4.2.2/API 17, MY16ADA, device, board, hardware and ordinary shell UID 2000 before diagnostics. Any mismatch stops before CarPlay is connected.
4. **T01 — installed receiver applicability:** it reads `ro.build.display.id` and `ro.build.id`, then tries the known `jmcs` digest. `installed_analysis_artifact_applicable` is true only when a build property equals `1.F1A2.45` and the current `/system/bin/jmcs` digest equals the archived analysis digest. If a build property is absent, that part stays unknown; a property-only match is not a binary match.
5. **T02 — diagnostic accessibility / disconnected baseline:** the tool records one `ps`, filtered bounded `logcat`, `dumpsys window`, and `dumpsys activity services` result. Raw output is summarized in memory. Missing commands, unsupported syntax, permission denial and unavailable services are recorded once; independent fixed observations continue unless transport/timeout/output bounds require stopping.
6. When prompted, connect the iPhone through normal factory CarPlay and wait for normal operation. **T03/T04 — initialized session:** one connected `ps`, bounded log summary, Window Manager snapshot and Activity Manager service snapshot are collected. Log summaries count existing receiver, `/info`, SETUP, stream/display lifecycle and Type111 text markers. Window/service output records only allowlisted marker counts and same-line co-occurrence, not source lines. This checks state relationships at a common capture point; it does not prove process ownership or accepted capability.
7. When prompted, disconnect CarPlay normally and wait for the factory UI to return. **T05 — restoration:** the collector takes the same focused process/log/window/service observations and asks the owner to confirm factory Navigation, cluster, center display, warnings and audio are normal. If not, the run is `RESTORATION_UNCONFIRMED`; it does not claim a pass.

Each run is saved outside the checkout under:

```text
~/Library/Application Support/ClarityLink/CL-T111-CAR-TEST-29/CL-T111-CAR-TEST-29-<UTC timestamp>/capture.json
```

The run directory is mode `0700`; `capture.json` and the optional analyzer report are mode `0600`. The serial is not stored. No raw logs, window text or downloaded executable is retained. To render the sanitized report, copy the exact path printed by the collector:

```sh
cd '/Volumes/ClarityLink USB Drive/ClarityLinkStudio/worktrees/cl-t111-honda-negotiation-21'
python3 tools/honda-readonly-preflight/diagnostic_results.py \
  '/private/path/printed/by/collector/capture.json' \
  --output '/private/path/printed/by/collector/analysis.json'
```

## Diagnostic access decisions

No privileged operation is included. All questions in T01–T05 can be answered as far as available through ordinary UID 2000 shell operations. The target executable hash uses the existing BusyBox read operation or the one fixed read-only ADB pull and host SHA-256. Process lifecycle uses only the `jmcs` row filtered from `ps`; no process maps, smaps, FDs, memory, or `/proc/<pid>` reads are necessary.

Historical records confirm ordinary-shell denial on `jmcs` maps/smaps/FDs and `ENOSYS` for `process_vm_readv`. Stage A's single `su -c id` established a prior UID-0 result; it does not authorize a new privileged read. Stage B uses 35 root reads and five helper pulls, and documents SuperSU prompt/daemon/log side effects and a helper-binding race. Step 40E4 found no reviewed zero-persistent-write `su` path. Those root observations could describe process internals but would not establish receiver-owned Type111 admission, authentication authority, independent stream lifecycle, or a supported frame sink, so they are excluded. The previous absence of `/sys/fs/selinux/enforce` is not treated as proof of SELinux status; the collector reports SELinux only when diagnostic output explicitly contains an AVC/SELinux denial.

## Reading results for the Type111 work

- Exact build-property and `jmcs` hash match makes the prior static `1.F1A2.45` analysis applicable to the installed executable. A mismatch or unavailable hash means do not transfer those binary-specific conclusions to this unit; retain all remaining diagnostic observations as separate evidence.
- `TYPE111_MENTIONED_IN_AVAILABLE_LOGS` means text matching the Type111 marker occurred in the bounded log excerpt. It does not prove a request was negotiated. `TYPE111_NOT_OBSERVED_IN_AVAILABLE_LOGS` and `LOGS_INCOMPLETE` are not proof the phone did not request Type111.
- Window/service marker counts and same-line co-occurrence identify text present in one bounded state snapshot. They can guide a later contract investigation but do not prove framework ownership, display admission, or causal relations.
- PID/count changes show only process-list differences around connect/disconnect. Stable PID does not prove a stream was initialized; a change does not identify Type110 or Type111.
- Confirmed restoration supports ordinary factory lifecycle continuity only. It does not prove warning priority or physical external-display admission.

If those diagnostics expose no receiver-owned accepted-feature/session state, keep the four Honda contracts unresolved: Type111 capability/SETUP admission, authenticated receiver-session authority, independent Type111 transport/teardown with Type110 continuity, and Display 1 frame admission/warning/restoration. Continue the existing offline independently authored receiver/API17 work; do not infer or add a Honda ABI from these observations.

## Verification and prerequisites

Offline only: no Honda, ADB, or iPhone operation occurred. New focused collector/analyzer tests cover exact-target rejection, fixed legacy commands, all owner gates, command errors, timeout/output/transport stops, no retry after denial, connected and restoration phases, private output mode, sanitization, host hashing/pull limits, exit-code preservation, and analyzer integration. Relevant existing campaign, read-only parser, Stage A and Stage B tests are also run before publication. `safeForHonda() == false`, `HONDA_TYPE111_NOT_PROVEN`, and `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED` remain in force.

**Runtime prerequisite:** the checked-in vehicle-testing policy currently states that live Honda execution uses a current exact-source review and one-use authorization through its fixed comprehensive controller, and it has no current approved session. This narrow collector is not enrolled in that controller. The new `--execute` mode has interactive gates, but those prompts alone do not override the repository policy. Obtain confirmation that the exact reviewed T01–T05 scope is authorized under the applicable policy before any live run. Do not run during this implementation task.
