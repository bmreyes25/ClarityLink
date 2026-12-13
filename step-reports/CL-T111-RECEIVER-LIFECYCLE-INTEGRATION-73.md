# Campaign 73 — receiver initialization, publication and shutdown

[PR #213](https://github.com/bmreyes25/ClarityLink/pull/213) from `3b353f1`,
[issue #60](https://github.com/bmreyes25/ClarityLink/issues/60). **JMCS remains
unconnected.** Version **0.0.1.16**, offline only, `safeForHonda() == false`.

**Question** — Can a receiver keep its session private, rebuild stock objects
on every request, and still select, confirm and withdraw a native contribution?

**Method** — Keep primary control and writing in one receiver, following the
[factory precedents pinned in Campaign 66](CL-T111-MIB2-COMPARATIVE-ENGINEERING-66.md).
Use [Audi](https://github.com/kamgurgul/mib2q-carplay/blob/07bc417cf03c9cb49d79334cef9e440ecb9c85f2/docs/deploy/altscreen-mhi2q.md)
for preflight and stock fallback and [Škoda](https://github.com/harman-f/mhi2_altscreen_carplay/blob/4b76f1626abacc45af2c8edeaeb4187b39d62c6b/docs/architecture/RUNTIME_CONTRACT.md)
for the lifetime of the independent display. No binary interposition.
Compare the same loopback requests on two host builds of [PlayPort](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/src/main/java/com/shilapi/xcertplay/airplay/AirPlaySession.kt#L300-L396).

| Control | Observed result |
|---|---|
| Unmodified receiver, native library loaded | Two stock replies, zero calls. The expected publication receipt was absent. |
| Development callbacks, library missing | Lazy loading initially stopped the control thread. Moving initialization before session startup and handling unavailable linkage restored both stock replies. |
| Development callbacks and native library | Three native replies per run verified at the peer, including a pipelined OPTIONS and GET. One selection interrupted before writing produced EOF, zero bytes and no receipt. |

**What changed** — The [stock builder](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/protocol/src/main/java/com/shilapi/xcertplay/airplay/AirPlayInfoPlist.kt#L27-L53)
produced equal bytes with different primary objects and arrays. The original
single-array assumption failed. [The native operation](../src/claritylink-jmcs/native/info_augmentation.c)
binds the *exact* primary only during one encode. It reuses the existing
registration and response copy, ends its temporary display state and returns
only detached bytes. Equal but unrelated arrays, failed encoding and closure
during encoding returned no candidate. No descriptor builder changes.

The [development owner](../tests/jmcs/native/PlayPortPublicationProbe.kt) binds
one connection before startup. Only its own stock plist, generation and lab
FPS cross JNI. Two explicitly added source callbacks select bytes before
framing and report the exact request and response after a successful batch
flush. The receiver retains authentication, framing and writing. The
[Campaign 72](CL-T111-RECEIVER-INTEGRATION-72.md) generic notification is
unused. Existing close callbacks retire pending work. An unrelated connection
reusing the sequence number received stock and could not withdraw the owner.

**Verification** — The client checked status, sequence, length and exact body
bytes, then decoded and compared every original field including primary,
audio and HID data. An invalid rate and explicit withdrawal returned byte-exact
stock on the same connection. A replacement began primary-only. Eight repeat
runs passed. These are real development receiver replies to a local client
with explicit lab capability inputs. No phone, negotiated capability, SETUP,
media, factory Type110 continuity or Honda operation was demonstrated.

The host used CoreFoundation, JNI checks and separate ASan/UBSan tests.
The API 17 ARMv7 softfp/VFPv3-D16 shared library and Thumb Unicorn ran the
new operation with an owned test count in place of a plist encoder. The
PlayPort JVM and host CF adapter ran only on macOS.

**Repeat** — The [optional test](../tests/jmcs/native/test_playport_publication.py)
checks 38 pinned [GPL-3.0](https://github.com/youcci/playport/blob/9a0882dd0ffe48e467b59d58b12d81391df55ade/LICENSE)
sources and builds both variants in temporary storage. No upstream file is
modified or vendored. Set `CL_PLAYPORT_SOURCE` to the pinned checkout and
`CL_PLAYPORT_CP` to Kotlin stdlib, Bouncy Castle bcprov-jdk18on 1.79 and SLF4J
API/simple 2.0.20. With JDK 25, JAVA_HOME, kotlinc 2.4.20 and NDK r23c run
`python -m pytest -qs tests/jmcs/native/test_playport_publication.py`.

**Decision** — Keep JMCS as the factory owner. The [reviewed initialization
contracts](../docs/research/cl-if-02a-receiver-contract-discovery.md) and
[service surface](CL-T111-FACTORY-RECEIVER-INTEGRATION-70.md) do not expose
even an optional per-request result selector. A loaded library cannot make
the receiver choose its output. The first useful new input would be a
version-matched authorized callback contract for choosing the response body
with owner-scoped cancellation. Bind it to the existing producer and compare
stock, contributed and restored output. No routine vehicle capture supplies
that contract. Step 2 still needs genuine compatibility, Step 3 initialized
JMCS invocation and cleanup, Step 4 receiver publication and verified primary
restoration. No numerical advance or deployment authorization.
