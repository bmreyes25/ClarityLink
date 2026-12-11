# Roadmap dependencies

```mermaid
flowchart LR
  R0[CL-R0 repository foundation] --> R1[CL-R1 warning race]
  R1 --> R2[CL-R2 emulator isolation]
  R2 --> R3[CL-R3 Binder-to-View]
  R3 --> R4[CL-R4 Type111 fixture-to-View]
  SDK[Supported receiver interface or authorized build] --> R5[CL-R5 authenticated extension contract]
  SDK --> A[Initialized receiver advertisement]
  R5 --> B
  A --> B[Same-session phone acceptance and Type111 SETUP]
  B --> C[Authorized independent media]
  C --> R6[CL-R6 Honda integration contract]
  R4 --> R6
  L[Offline owner and transport tests] --> R6
  D[Concurrent decode and recovery bench] --> R6
  R6 --> R7[CL-R7 authorized hardware validation]
  R7 --> R8[CL-R8 integrated navigation]
```

Arrows are prerequisites for integrated acceptance. Offline development can proceed on separate paths. CL-R5 requires a supported interface. CL-R7 requires separate hardware authorization, restoration evidence and safety review. See the [receiver decision](../status/current.md#campaign-58--session-ownership-experiments).
