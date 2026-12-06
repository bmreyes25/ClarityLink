# ClarityLink architecture

## Goal

PRIMARY GOAL: iPhone-origin Type111 secondary CarPlay video on factory Display 1, simultaneous with normal Type110 on Display 0.

Keep factory Type110 CarPlay on the center display while a legitimate, independent Type111 navigation video stream reaches the 2018 Honda Clarity instrument cluster. The selected design extends the original Honda JMCS session and uses the existing ClarityLink media engine. It does not replace the receiver, replace the cluster, or create a second media engine.

## Target architecture and evidence

```mermaid
flowchart LR
  phone[iPhone] --> jmcs[Original Honda JMCS]
  jmcs -->|Factory Type110 remains stock| center[Center display]
  jmcs -.->|Type111 admission and authorized media handoff unproven| provider[Existing ClarityLink media provider]
  subgraph Lab[Campaign 47 synthetic API 17 pipeline in open PR 204]
    fixture[Synthetic Type110 and Type111 fixtures] --> provider
    provider --> generation[ReceiverGeneration]
    generation --> jni[JNI]
    jni --> codec[NVIDIA MediaCodec]
    codec --> texture[TextureView]
    texture --> presentation[Standalone Android Presentation]
  end
  presentation -.->|Honda Display 1 ownership and restoration unproven| display1[Display 1]
  display1 --> cluster[Instrument cluster]
```

The solid lab path has been exercised with synthetic fixtures in the PR #204 API 17 candidate. The dashed links are unresolved Honda integration boundaries. The logical-display TextureView readback does not prove WindowManager composition or physical panel scanout.

## Implemented in the current candidate

PR #204 records a persistent receiver-bound media provider, stream-generation checks, JNI delivery to MediaCodec, and a Presentation-hosted TextureView. Campaign 47's synthetic API 17 run exercised concurrent Type110 and Type111 fixture streams, withdrawal, stale-frame rejection, primary continuity, and resource cleanup.

Campaign 48 removes a failure branch that could disconnect the entire receiver when Type111-only closure was unconfirmed. The native stale-generation regression passed. The intermittent trigger remains unknown, and the added Android failure-path assertion has not run. PR #204 is open and unmerged; these results are not yet on main.

Earlier public campaign reports document offline JMCS binary analysis, an offline modification prototype, and a callback-to-test-extension demonstration. They do not establish a production JMCS extension ABI or Honda runtime behavior.

For the next offline campaign, [alexpotv/Clusters at a pinned commit](https://github.com/alexpotv/Clusters/tree/2b9844e4c174df281de99e8e084ae7ee52ad1f61) is the primary comparative Honda external-display reference. It targets a 10th-generation Civic, so its external-display service and overlay implementation do not establish a Clarity display contract or restoration behavior. See the [campaign 53 next action](../status/next-action.md) for the evidence boundary.

## Evidence classes

| Evidence | What it establishes | What it does not establish |
|---|---|---|
| Offline JMCS analysis and native demonstrations | Source-matched analysis and limited offline execution against archived artifacts. | A supported production hook, initialized live session, installed modification, or Honda Type111 behavior. |
| Campaign 47 synthetic API 17 pipeline | Existing provider-to-renderer plumbing can carry synthetic fixtures to TextureView content. | Genuine iPhone media, Honda Display 1 admission, warning ownership, or physical scanout. |
| Separate PlayPort iPhone observation | Genuine Type111 negotiation with that separate third-party receiver. | ClarityLink authentication, Honda JMCS delegation, or production credentials. |
| Historical Honda observations | Bounded receiver/platform facts from earlier authorized observation reports. | Honda Type111 playback, independent cluster video, or current authorization. |

## Invariants

- Preserve factory Type110 handling on the center display.
- Type111 authority, media, generation, teardown, and failure must remain independent from Type110.
- Use the existing ClarityLink provider, ReceiverGeneration, JNI, MediaCodec, TextureView, and standalone Presentation path.
- Do not infer Honda protocol fields or a callback ABI from prior art or synthetic models.
- A Type111 failure must not silently terminate Type110.
- `CARPLAY_DISCONNECTED => FACTORY_BEHAVIOR_ONLY` is a required target invariant, not a demonstrated property.
- `safeForHonda() == false`.

See [current status](../status/current.md), [blockers](../status/blockers.md), and the [next-action roadmap](../status/next-action.md).
