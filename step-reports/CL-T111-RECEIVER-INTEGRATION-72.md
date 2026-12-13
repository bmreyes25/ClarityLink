# Campaign 72 — receiver lifecycle integration

Baseline 8cd4ed2 on [#213](https://github.com/bmreyes25/ClarityLink/pull/213).
[Issue #60](https://github.com/bmreyes25/ClarityLink/issues/60) stays blocked.
**No supported JMCS connection was established.** Accepted version **0.0.1.16**.
Offline only, `safeForHonda() == false`.

**Question** — Can the receiver delegate one lifecycle operation without
delegating its entire SETUP handler? Following the pinned [Audi](https://github.com/kamgurgul/mib2q-carplay/blob/07bc417cf03c9cb49d79334cef9e440ecb9c85f2/docs/deploy/altscreen-mhi2q.md)
and [Škoda](https://github.com/harman-f/mhi2_altscreen_carplay/blob/4b76f1626abacc45af2c8edeaeb4187b39d62c6b/docs/architecture/RUNTIME_CONTRACT.md)
designs, keep primary handling with the original owner. Separate exact parent
closure, child-only stop and successful delivery. Closure can revoke without
granting admission. The owner can retain its private session object.

## Method and observations

- **JMCS extension.** Even a close-only callback needs a supported subscription
  tied to the lifetime of the specific connection. The [reviewed observer](../research/runtime/43t1-r3c-registration-and-observer-audit.md)
  is global and replacing its consumer would displace stock. The [delegate](../docs/research/cl-if-02a-receiver-contract-discovery.md)
  and [service APIs](CL-T111-FACTORY-RECEIVER-INTEGRATION-70.md) offer no
  additive call with that correlation. Android [USB detach](https://developer.android.com/reference/android/hardware/usb/UsbManager#ACTION_USB_DEVICE_DETACHED)
  identifies a device. It cannot distinguish successive sessions on it.
  An external companion cannot select which JMCS generation to retire from these events.
- **Independent receivers.** The [previous LIVI delegate](../research/runtime/r6h-livi-patch-contract.md)
  claimed entire requests including primary handling. The newer Rust
  [Media interface](https://github.com/f-io/LIVI/blob/35223bff6ac9e6da2372e6eaa512fd3b87be95b0/native/crates/livi-cp/src/media.rs)
  separates screen handles and [teardown](https://github.com/f-io/LIVI/blob/35223bff6ac9e6da2372e6eaa512fd3b87be95b0/native/crates/livi-cp/src/stack/teardown.rs),
  but opening a screen requires protected inputs from its own stack.
  [xcertplay's shared module](https://github.com/shilapi/xcertplay/blob/1298fb35e29ee30e7bd849cb0e751b52aa22a13f/shared/build.gradle)
  requires API 28 and its [screen failure callback](https://github.com/shilapi/xcertplay/blob/1298fb35e29ee30e7bd849cb0e751b52aa22a13f/shared/src/main/java/com/shilapi/xcertplay/airplay/CarPlayMediaEngine.kt#L109-L121)
  closes the parent. Neither supplies factory continuity.
- **Implemented split.** [PlayPort's public handler](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/src/main/java/com/shilapi/xcertplay/airplay/AirPlaySession.kt#L39-L47)
  can receive individual screens and an exact session close. Its [control loop](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/src/main/java/com/shilapi/xcertplay/airplay/AirPlaySession.kt#L300-L346)
  signals `onSetupResponseSent` after a batch flush. The initial assertion that
  OPTIONS would produce no such callback failed. Three final two-connection runs
  each saw one OPTIONS, RTSP 200, **zero SETUPs, one flush callback and zero
  screens**. This signal alone cannot drive `CL_HONDA_DELIVERY_SENT`.

The [opt-in host probe](../tests/jmcs/native/PlayPortLifecycleProbe.kt) used
unmodified PlayPort control code over loopback. An unrelated connection ended
first. The [native test](../native/tests/honda_setup_provider_integration_test.cpp)
confirmed the pending listener stayed open. Only the matched EOF triggered
revocation, once. The pipe carries test synchronization and close only.
The pending child, authority and primary are synthetic and local to the native
test. No pairing, phone, Honda software, video or credentials were involved.

**Defect and correction** — Before the fix, rollback closed the listener but
the provider accepted a replacement on the ended generation. Closure during
response release could also return fallback after teardown. The existing
[bridge](../src/claritylink-jmcs/native/honda_setup_bridge.c) now defers cleanup
across synchronous callbacks, rolls back pending state and revokes the prepared
parent once per result through the existing transport and provider. A previous
cleanup error stays visible. Late delivery and restaging fail. The queued
primary drains, each response is released once and child-only failure still
allows retry. Callers must serialize events on the owning queue.

Host ASan/UBSan and native regression tests passed. NDK r23c ARMv7 softfp
VFPv3-D16 ran the C harness and a separate test linked to the existing shared
library on the preserved Android 4.2.2 emulator. The latter imported the four
bridge lifecycle functions and ran the close, failure and commit cases.
Native pytest passed 15 with one unrelated x86 preload skip. The JVM test ran
separately. All three external projects declare GPL-3.0. No third-party source
or binaries were added.

To repeat the optional probe, use the pinned external [JVM 21 protocol](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/build.gradle.kts)
and its runtime dependencies in `CP`. This run compiled the unmodified control
sources with Kotlin 2.4.20, Bouncy Castle 1.79 and SLF4J 2.0.20 outside the repo.

```sh
SANITIZERS=address,undefined tools/build_r7b_host.sh
kotlinc -jvm-target 21 -cp "$CP" tests/jmcs/native/PlayPortLifecycleProbe.kt -d "$TMPDIR/probe.jar"
kotlin -cp "$TMPDIR/probe.jar:$CP" PlayPortLifecycleProbeKt
```

**Decision and next action** — Retain JMCS. A supported owner callback can
hand off a scoped child operation while keeping stock dispatch internal. Bind
the first version-matched callback to its exact lifetime and reject unrelated
or late events. Enable only on explicit completion of that accepted child's
response. A public receiver running separately cannot confer this authority.
No further ordinary vehicle capture would resolve it. Step 2 needs receiver
compatibility, Step 3 initialized delegation and revocation, Step 4 actual
publication, Type110 continuity and primary-only restoration. No change to
descriptor construction, authentication, display policy or installed software.
