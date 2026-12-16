# Active blockers — 2026-12-15

These are the current Phase 1 gates. Offline implementation continues where it does not depend on the blocked boundary. `safeForHonda()` remains `false`.

1. **Authorized Type111 media input.** There is no demonstrated ClarityLink path receiving genuine iPhone-origin navigation media from the Clarity platform under an authorized interface. Keep this as an explicit integration boundary. Do not implement protected key interception, protocol manipulation, or privileged receiver deployment.
2. **API 17 decoder first-frame reliability.** The standalone candidate's synthetic primary 800×480 fixture produced no decoded output; one CSD variation did not resolve it. A same-codec, same-fixture A/B must isolate MediaExtractor format/CSD input from the existing Annex-B/CSD adapter and record decoder output buffers and Surface callbacks.
3. **Supported secondary-display presentation.** The API 17 guest used for the candidate did not expose a verified HDMI/secondary display. A hosted runtime pass without a visible second display does not qualify independent Presentation output or physical scanout.
4. **Clarity geometry and factory priority.** The Civic 584×192 at y=20 profile is a laboratory assumption. The Clarity physical navigation aperture, speedometer/power composition, warning priority, and reverse-camera preemption are not accepted for Phase 1.
5. **Factory feature continuity and recovery.** Factory Type110, audio, Siri, touch, steering controls, warning behavior, reverse camera, disconnect/reconnect, and complete independent restoration have not been qualified together with ClarityLink navigation.
6. **Resource and thermal limits.** No accepted CPU, memory, frame-timing, or thermal budgets exist for the Clarity workload.
7. **Source redistribution boundary.** CivicAltScreen has no declared upstream license. The public developer discussion grants reuse/adaptation with attribution, but copied-source redistribution terms need explicit confirmation before import.
8. **Public history remediation.** PR #215 is closed to prevent merge, but source and implementation guidance remain in public branch history and discussion. The no-force-push rule prevents history rewriting in this task. Do not claim the exposure is purged.

Do not start Phase 2 while any Phase 1 product gate is open. Do not repeat receiver-advertisement experiments without a new authoritative input that can answer the authorized media boundary.
