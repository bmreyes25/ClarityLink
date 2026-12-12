# CL-T111-FACTORY-RECEIVER-INTEGRATION-70 — factory service boundary decision

## Question → method → observation → conclusion → next action

**Question →** Can an existing Android CarPlay or Mitsubishi ExternalDisplay
service provide a legitimate connection from newly developed ClarityLink
Type111 functionality into the original JMCS-owned CarPlay session, including
advertisement and independent stream admission?

**Method →** Checked the prior service, native proxy, receiver ownership, and
display-host audits before examining the integration contracts and their
source-backed interface summaries. Compared each boundary with the minimum
receiver-owned responsibilities exposed by the pinned Audi/Škoda design:
original receiver retains session/authentication/Type110; its extension gets
an in-process contribution point for `/info`, SETUP, and teardown. Reused the
existing Campaign 69 descriptor and ClarityLink lifecycle work as requirements;
no descriptor or media implementation was changed. Offline static-evidence
review only. No Binder transaction, device, vehicle, connected iPhone, or
private artifact access occurred.

### Interface classification

| Boundary | Established responsibility | Integration value | Missing for JMCS Type111 |
|---|---|---|---|
| `CarPlayApService` Binder | App/phone/call/audio/UI/navigation state and display controls; exported service and callbacks are recorded in the prior static audit. | Could coordinate application-facing state if an authorized caller contract were established. | No native AirPlay session identity, mutable `/info` or SETUP object, pre-serialization contribution/withdrawal point, or Type111 stream ownership. Exported status and no component permission do not prove caller authorization. `setVideoPath` switches AV route 11; it is not a frame sink. |
| `CarPlayApServiceApiLib` callbacks | Callback names cover app, phone, navigation, and Siri categories; parts of Proxy bodies were not decoded in the prior audit. | At most an app-service observer under the favorable interpretation. | No argument carrying JMCS session/generation, request/response, primary descriptor, or stream. Even an app-state callback cannot publish the secondary display into the receiver's serialized response. |
| `ExternalDisplayApService` Binder | LVDS/display status, interrupts, channel/info and meter/control callbacks. | Coordinates existing factory display controls. | No CarPlay session authority, descriptor publication, external stream admission, or Surface/View/frame/H.264 input. Exported service does not establish caller authority. |
| `ExternalDisplayOutService` | Owns WindowManager roots for Honda UI on Display 1; `onBind()` returns null. | Existing ClarityLink display host work can target a separately owned Android display under its own lifecycle. | Its `InterfaceWindow` methods are in-process implementation details, not an external API; it has no receiver session and no supported cross-process arbitrary decoded-frame handoff. |
| `libcarplay_proxy.so` registration | JMCS-linked callback dispatcher for stock auth/audio/screen records. Static audit found screen registration is one-shot and a second registration rejects; it forwards fixed stock callbacks. | Identifies the existing native callback ownership boundary. | Not an additive observer/plugin API: no session-scoped registration, Setup/request-response mediation, or independent callback ownership. Replacing/unregistering the stock record would endanger Type110 and is not a compatible extension. |
| ClarityLink companion/state/advertisement/SETUP/media | Project-owned lab descriptor, primary preservation, capability/generation validation, withdrawal, SETUP bridge, transport, provider and decoder pipeline. | Implements the missing secondary-display responsibilities independently and is reusable behind an owner boundary. | It is not called by initialized JMCS and has no JMCS-issued session handle or authorization. Separate process initialization and synthetic fixtures do not create that authority. |

The precise public/service route examined here is **not a usable same-session
integration boundary**. App status, session ownership, primary ownership,
secondary representation, advertisement, stream admission, and media routing
remain separate responsibilities. The checked services can support pieces of
application or display coordination, but none owns the native session or can
contribute a second descriptor before JMCS serializes its response. An
ExternalDisplay operation cannot supply missing receiver authority.

### Architecture decision

Campaign 66's pinned Audi/Škoda work materially informs the decision: their
extension contributes under the original receiver's session and Type110 owner
through receiver-local `/info`, SETUP, and teardown seams. The transferable
requirement is that ClarityLink's existing owner/advertisement code be invoked
by the live receiver while it holds that session—not that Honda have written
Type111 code first, nor that QNX hooks be copied. The reviewed Honda Android
services are app/display coordination services, while the existing
`libcarplay_proxy` record is singleton stock callback dispatch. Neither is the
Audi-style additive receiver extension boundary.

An independently initialized receiver could implement Type111 itself, but no
evidence shows how it would share JMCS's authenticated iPhone session or avoid
competing for the original Type110 connection. It is therefore a distinct
architecture, not an adapter for the current objective. A standalone
ExternalDisplay host likewise solves only presentation ownership. Neither
alternative currently has a concrete, authorized experiment that answers the
same-session requirement.

**Conclusion →** No compatible adapter can be written against the examined
service contracts without inventing a session handoff or using a private,
non-additive receiver mechanism. No code or tests were added because there is
no established interface contract to target; a Binder mock or synthetic JMCS
object would only repeat modeled behavior. This closes the reviewed
CarPlay/ExternalDisplay Binder route for same-session Type111 integration; it
does not prove no future authorized JMCS extension interface can be developed.
Accepted version remains **0.0.1.16**, and `safeForHonda() == false`.

**Next action →** Continue Step 3 only if a concrete, version-matched and
authorized receiver contribution contract becomes available—whether a
documented plugin/API, an authorized build integration, or another supported
in-process callback mechanism. It must expose the live session/generation,
unchanged primary state, accepted capability, a synchronous pre-serialization
advertisement contribution/withdrawal point, and child teardown ownership.
Then adapt the existing project-owned state and advertisement path and test
Type110-preserving positive/negative controls. No additional ordinary Honda
service/lifecycle capture can reveal such a development contract; no vehicle
evidence is requested. Display admission remains a separate contract.

## Verification and scope

- Checkout and PR #213 were verified at starting commit
  `b240f7b48f1df7932ebc65d32418c2e18d46f01a`; its integration base was
  `codex/cl-repo-main-integration-52` at
  `8ed74d897e3716a1d0466c177a790fa8462934e5`.
- The bounded interface findings are recorded in the prior source-backed
  reports: `research/carplay/carplayservice-api-surface.md`,
  `research/display/externaldisplay-api-surface.md`,
  `research/display/externaldisplay-host-flow.md`,
  `research/runtime/43t1-r3c-honda-service-boundary-audit.md`, and
  `research/runtime/43t1-r3c-libcarplay-proxy-interface-audit.md`. This
  campaign reconciles their distinct contracts against Steps 2–4; it does not
  repeat artifact acquisition or runtime experiments.
- No source implementation, runtime, or test result is claimed. Verification
  is a source/report contract cross-check and repository documentation/public
  safety checks only.
- No vehicle or installed receiver changes were made. Factory Type110,
  authentication, warning priority, and restoration behavior remain protected
  requirements; `safeForHonda() == false`.
