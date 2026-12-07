# CL-T111-ZERO-BUDGET-28 RESULT

## Outcome

**Offline preparation only. No vehicle, ADB, iPhone, or root command was run.** `safeForHonda() == false`, `HONDA_TYPE111_NOT_PROVEN`, and `VEHICLE_DEPLOYMENT_NOT_AUTHORIZED` remain unchanged.

The host-side addition is [diagnostic_results.py](../tools/honda-readonly-preflight/diagnostic_results.py). It reads saved JSON result records, applies a 1 MB per-record bound, and emits a sanitized operation/classification report. It never opens ADB or contacts a device. The existing collector and controller remain source-hash pinned and unchanged.

## Evidence question → method → observation → conclusion → next action

| Question | Existing evidence and method | Observation / conclusion | Next action |
|---|---|---|---|
| Does the installed receiver match archived build 1.F1A2.45? | Compare a current hash of `/system/bin/jmcs` to archived SHA-256 `cbc7ba…c232`. | Archived image is identified; current installed image is not. Earlier target SHA utility attempt was unavailable. Do not infer a match from properties alone. | A future short collector should try only the already documented `/system/xbin/busybox sha256sum /system/bin/jmcs`, ordinary shell first, once. If unavailable or denied, record the specific failure and stop that datum. |
| Which diagnostics expose connected-session state? | Existing 40E established legacy `adb shell`; the historical collector already has bounded `dumpsys display`, `window`, `SurfaceFlinger`, `logcat -d -t 500`. | The command families exist; their current connected output and API17 syntax are not established for this receiver build. | One baseline plus one connected and one post-disconnect snapshot of those four fixed commands, with no broad process/network inventory. |
| Can display descriptor or accepted feature state be read? | Existing display and window diagnostics and archived/static analysis. | No known diagnostic output contract exposes the production receiver's accepted-feature state or Type111 descriptor. | Inspect only those bounded snapshots and filtered existing log markers; if absent, retain `NOT_EXPOSED`, not “feature rejected.” |
| What lifecycle facts could a session add? | 40E already observed `jmcs` identity continuity and thread-count increase. | Repeating inventories adds little. A timestamped PID/start-time observation before connect, connected, and after disconnect could show restart/continuity; it cannot identify Type111 ownership. | Collect only process identity tuple at the three states if the approved fixed collector supports it; never read process memory or attach. |
| Which denials matter? | Historical ordinary-shell maps/smaps/FD denials; `process_vm_readv` returned ENOSYS; USB monitor absent; SELinux enforce path absent in 40E. | Maps/FDs do not establish an OEM extension ABI or session authority. Root via the extant `su` has side effects and is not zero-write. | Do not repeat denied reads or invoke `su` in this session. Explore only existing logs/dumpsys and archived artifacts. |

The missing native evidence is deduplicated to four contracts: (1) receiver-owned Type111 capability/SETUP admission and response schema, (2) authenticated receiver-session authority/delegation, (3) independent Type111 transport and per-stream teardown while Type110 continues, and (4) supported Display 1 frame admission, warning priority, and restoration. A version hash or process snapshot cannot prove any of these contracts.

## Framework mapping

| Responsibility | Existing source | Honda-specific contract still missing |
|---|---|---|
| Honda compatibility layer | `src/claritylink-jmcs/claritylink_jmcs/` and `src/claritylink-negotiation/type111_setup_contract.py` | Actual receiver SETUP schema, Type111 dispatch, and known Type110 preservation behavior on the installed binary. |
| Receiver integration boundary | `src/claritylink-negotiation/native_setup_txn.c`, `wrapper_contract.py`, `trampoline_contract.py` | Supported receiver-owned call/extension boundary and authorized session linkage. |
| Capability negotiation | `src/claritylink-jmcs/claritylink_jmcs/capabilities.py` | Honda `/info` ownership and accepted-feature semantics. |
| Type111 transaction/lifecycle | `setup_transaction.py`, `lifecycle.py`, `presentation_stream.py`, `response_delivery_model.py` | Honda admission, distinct stream transport, receiver authority, and independent cleanup contract. |
| Independent media reception | `src/claritylink-jmcs/claritylink_jmcs/session.py` and `src/claritylink-negotiation/` | Genuine production-authenticated stream context and independent Type110 continuity evidence. |
| API17 media/frame delivery | Existing API17 lab receiver, Binder/PFD and decoder components under `android/` and `src/` | Honda-owned media sink/frame acceptance. |
| Warning-aware presentation | `src/claritylink-honda/failsafe_coordinator.py` and `src/claritylink-negotiation/external_alt_screen.py` | Display ownership, factory warning precedence, physical geometry, revocation and restoration. |

## Tool use and verification

The classifier distinguishes missing executable, unsupported syntax, missing diagnostic interface, not-initialized markers, unsupported kernel functionality, permission denial, vendor restriction, filesystem restriction, and explicit SELinux denial. Empty output remains `EMPTY_OR_NOT_INITIALIZED`; SELinux is reported only when an AVC/SELinux denial string is actually present. Raw output is omitted from its report.

```sh
python3 tools/honda-readonly-preflight/diagnostic_results.py /private/path/results.json \
  --output /private/path/classified-results.json
```

Expected input shape is a JSON array of `{ "operation": "...", "stdout": "...", "stderr": "...", "host_status": "SUCCESS" }` rows; `timed_out` and `output_limited` booleans are optional. Store both files outside Git with owner-only permissions.

Focused tests: `./.venv/bin/pytest -q tests/honda/test_diagnostic_results.py tests/honda/test_campaign_runner.py tests/honda/test_readonly_preflight.py` — **168 passed**. These tests cover the new offline result classification plus existing fixed-controller behavior. They do not verify vehicle command availability.

## Next stationary session sheet

**Do not run a vehicle command from this report yet.** The checked-in collectors are either frozen broad campaigns (135/162 operations) or the Stage B root campaign (35 `su -c` reads plus five helper pulls); neither matches this short scope. The current compact analyzer consumes saved output but is not an ADB collector. A small fixed-profile legacy-ADB collector with an exact-target/session consent gate is still required before this can become executable. This is the specific acceptance gap; prior campaign permissions are not reused.

Once that collector is reviewed, the owner session should include only:

1. **T111-1 identity/build** — fixed `getprop` identity set, ordinary `id`, and one pinned BusyBox SHA-256 attempt. Confirm exact existing ADB endpoint privately; one connected target only. Success: Android 4.2.2/API17, expected board/hardware, ordinary UID 2000, exact hash match. Stop on mismatch, transport failure, prompt, or unsupported command. No `su` fallback.
2. **T111-2 connected diagnostics** — normal iPhone CarPlay connect; one bounded `dumpsys display`, `dumpsys window`, `dumpsys SurfaceFlinger`, and `logcat -d -t 500` snapshot while factory displays remain normal. Success means only that the output was captured and parsable; presence of Type111 evidence must be explicit. Stop on warning, abnormal display/audio, timeout, permission denial, or unexpected output. No log clear, app launch, or UI modification.
3. **T111-3 lifecycle/restoration** — ordinary disconnect, one process identity tuple and the same bounded display/window/layer/log snapshot; verify normal factory Navigation, cluster, center display and audio. No retry after a denied operation. Ordinary power-off is appropriate only after normal factory restoration; retain raw outputs privately and report whether it occurred.

Required owner readiness prompt for the eventual approved run: **“Is the Honda ready for this experiment?”** A YES must cover stationary Park, parking brake, owner present, the reviewed power state, normal factory displays, and no abnormal warnings. The exact endpoint and one session scope must be confirmed once before collection. This report does not request or consume that authorization.

## Limits and fixed roadmap

The analyzer cannot recover evidence that the target did not expose. In particular, accepted-feature state, authenticated session delegation, Type111 payload/keys, a frame sink, and warning arbitration may remain unobservable through legitimate diagnostics. For those, the alternative is archived-artifact analysis or an independently authored receiver validated in an isolated lab with legitimate authentication; neither proves Honda integration. Do not attempt to obtain them by receiver injection, memory reads, security-policy changes, or repeated denied operations.

Roadmap: (1) finish and review the compact fixed collector offline; (2) run one approved normal CarPlay observation session; (3) update the evidence ledger with observed/absent/denied distinctions; (4) continue the existing independent receiver and API17 lab work; (5) only implement Honda integration after session authority, Type111 admission/transport, Type110 continuity, and display/warning contracts have evidence. No purchase is a prerequisite or proposed next step.
