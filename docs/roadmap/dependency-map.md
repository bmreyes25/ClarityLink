# Roadmap dependencies

```mermaid
flowchart LR
  P[Project-owned companion and media path<br/>implemented; local API17 process load verified] --> S
  SRC[Authorized JMCS source/build package<br/>and receiver protocol contract] --> S[Receiver-owned /info and Type111 SETUP call sites]
  S --> I[Genuine iPhone accepts same-session Type111]
  I --> M[Receiver-owned authenticated media handoff]
  M --> D[Concurrent Type110 / Type111 decoding]
  D --> O[Supported Display 1 output and warning-safe presentation]
  O --> R[Exact-version recovery and restoration verified]
  R --> V[Separately authorized Honda validation]
```

The existing companion, provider, JNI/decoder and Android display-host work can be retained. Its synthetic contracts and the API17 ARMv7 process-load result do not establish receiver integration. Campaign 60 identifies the missing dependency as authorized JMCS source/build inputs or a licensed integrator package with documented session, display, SETUP, media, and teardown interfaces. No additional filesystem collection can satisfy this dependency.

The prior Honda dual-decoder result (28/30 frames per NVIDIA decoder with CarPlay disconnected) establishes basic concurrent decoder capacity, not coexistence with the factory Type110 decoder. Treat decoder coexistence, Display 1 frame admission/geometry, warning preemption, and exact-component restoration as later integrated validation gates. Keep `safeForHonda() == false`; this graph grants no vehicle or deployment authorization.
