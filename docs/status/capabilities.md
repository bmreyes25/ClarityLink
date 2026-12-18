# Capability and evidence matrix

The physical Type111 result below is an owner-reported private experiment on one vehicle. It is not evidence that the public ClarityLink application implements the same integration or is ready for release. See the [December 17 milestone record](milestone-2026-12-17.md).

| Capability | Current state | Evidence boundary |
|---|---|---|
| Preserve factory Type110 on the center display | Selected invariant | Existing factory behavior remains the baseline; no ClarityLink Type110 replacement is planned. |
| Genuine Type111 Apple Maps view on the Clarity cluster | Demonstrated once on one 2018 Honda Clarity PHEV Touring on 2026-12-17, according to the owner's private readiness record | Not independently reviewed or reproducible from a public build; full Type110 feature continuity, all warning states, long-duration behavior, recovery, and other vehicles/firmware remain unverified. |
| Original JMCS secondary-display support | Offline research and prototype work only | The production extension boundary and genuine initialized-session callback are unresolved. |
| Native Type111 transaction/receiver model | Synthetic offline native prototype on main; `/info` augmentation requires explicit synthetic opt-in | No Honda receiver ABI, session authority, Type111 SETUP, or live dispatch is established. |
| Host raster/lifecycle model | Bounded host-memory synthetic prototype on main | It is not Android display admission or physical output. |
| Genuine iPhone Type111 negotiation | Observed with a separate PlayPort receiver | It is not ClarityLink, not Honda JMCS, and not production authentication proof. |
| Persistent media provider and ReceiverGeneration | Synthetic Type110/Type111 integration candidate | PR #204 records synthetic API 17 lab results; the PR is unmerged. |
| JNI and NVIDIA MediaCodec | Synthetic fixture decode and TextureView submission | API 17 laboratory evidence only. No Honda decoder path is established. |
| Public ClarityLink Presentation on Honda Display 1 | Not established | The private experiment's physical output does not establish that the public ClarityLink application can obtain a supported display handoff, warning priority, or physical scanout. |
| Type111 withdrawal failure handling | Targeted correction and native regression in PR #204 | Intermittent trigger and Android failure-path runtime assertion remain unresolved. |
| Honda vehicle readiness | No | The one-unit demonstration is not a release qualification; `safeForHonda() == false` and no vehicle integration is authorized by this repository. |
