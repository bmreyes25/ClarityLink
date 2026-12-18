# Type111 navigation demonstration — 2026-12-17

## Result

The owner reports that a private experimental implementation displayed a genuine Apple CarPlay Type111 Apple Maps navigation view in the instrument cluster of one 2018 Honda Clarity PHEV Touring. Factory Type110 CarPlay remained on the center display and the factory gauges remained visible during the demonstration.

This establishes a single-unit feasibility milestone for the original project objective. It does not establish a production-ready product, broad vehicle or firmware compatibility, or approval for future vehicle operation.

## Evidence basis

The result is recorded in the owner's private `READINESS-REVIEW.md` revision 3 and December 17 handoff. Those records are not included in this public repository. This public summary does not contain raw vehicle logs, private captures, identifying values, or receiver implementation instructions. The source and build artifacts remain in the owner's private research archive.

The records describe a real iPhone-origin navigation view and hardware video rendering on the tested unit. This is separate from ClarityLink's existing synthetic API 17 pipeline, emulator results, and third-party receiver observations. No independent reviewer has audited the private records or reproduced the result from a public build.

The existing offline check suite was also run on December 17 against an isolated copy of the later private source state, and all checks passed. It covered compilation, static compatibility checks, packaging, parser tests, privacy/network constraints, synthetic rendering, a recovery-script transformation, and shell analysis. These checks do not reproduce or qualify the in-vehicle Type111 behavior.

## Scope and limits

The demonstration was limited to one 2018 Honda Clarity PHEV Touring and its tested MY16ADA / Andromeda firmware. It does not establish compatibility with other Clarity years, trims, receiver revisions, or firmware.

The following remain unqualified with the Type111 view active:

- Full center-screen CarPlay continuity, including touch, audio, Siri, phone calls, steering controls, and reverse-camera transitions.
- Warning visibility and priority under all real navigation and vehicle states.
- Long-duration reliability, thermal behavior, and rendering smoothness under changing routes.
- Complete startup, clean withdrawal, reboot behavior, and independently verified factory recovery.
- A supported, redistributable production integration boundary for the public ClarityLink application.

The private experimental source is not incorporated here. Its receiver-level implementation needs separate security and safety review, and public redistribution terms for upstream-derived source are not established. No firmware, binary, application package, private capture, installation procedure, or protected session material is part of this milestone record.

## Project state

- Phase 1's physical feasibility objective: **demonstrated once on the tested unit**.
- Phase 1.1 stability and compatibility: **in progress / not qualified**.
- Public ClarityLink production integration: **not established**.
- `safeForHonda()`: **false**.

See [current status](current.md), [capabilities](capabilities.md), and the [active roadmap](../roadmap/claritylink-master-plan.md).
