# CarPlay R15 features: what ClarityLink has and what could come later

"R15" is Apple's CarPlay Communication Plug-in Release 15, the iOS 13 generation that added
multiple H.264 streams for instrument clusters, with view areas and safe areas (WWDC19 session 252,
WWDC23 session 10150). The Clarity's factory receiver (jmcs, firmware 1.F1A2.45) predates it:
ClarityLink adds the second stream by patching the session setup and `/info` in memory.

## Already working

| R15 feature | ClarityLink status |
|---|---|
| Second H.264 stream for the cluster (Type111 / `altScreen`) | Working since 2026-12-17 |
| Cluster display descriptor (size, physical size, frame rate) | `/info` override (`gen_info_override.py`) |
| View area with a safe area | Advertised. iOS keeps controls inside it, but Apple Maps street labels follow the map to the frame edge (measured 2026-12-18) |
| Frame-rate choice per display | `--fps 15/20/24/30/60` (below 30 not yet measured on the car) |

## Candidates for later, best value first

| Feature | What it would give | Feasibility on this unit |
|---|---|---|
| Keyframe request (`forceKeyFrame`) | Clean picture after any reconnect, no artifacts from a long GOP | The command string is in jmcs but `AirPlayReceiverSessionForceKeyFrame` was stripped; needs the command built by hand in the hook. Medium effort |
| Dark cluster map (night mode) | Cluster map that matches the gauges at night, independent of the center screen | jmcs has `AirPlayReceiverSessionSetNightMode` and the `nightMode` key; per-display appearance is newer than R15 and may not apply to the alt screen. Test first |
| Several view areas per display (for example full map and a compact maneuver card) | Switch the cluster between a full map and a small turn card to save CPU and keep gauges visible | Needs `viewAreas` arrays and view-area change commands the factory receiver never implemented. High effort |
| Turn-by-turn data without video (iAP2 route guidance) | Feed the factory cluster's own turn-by-turn page instead of a video stream: far less CPU, no decoder | Not R15 (iOS 10 iAP2), and jmcs shows no route-guidance support; would need new iAP2 handling. High effort, high value given the CPU limits |
| Cluster input (wheel buttons or knob to zoom the cluster map) | Control the cluster map without touching the phone | jmcs has a knob interface; mapping it to the alt screen is unproven. Research |

Not applicable: HEVC (the Tegra 3 decoder is H.264 only), wireless CarPlay (separate hardware question),
and the newest multi-screen CarPlay (iOS 17+), which needs Apple-certified vehicle integration.
