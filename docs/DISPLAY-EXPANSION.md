# Expanded cluster navigation

Goal: a larger map on the cluster while the speedometer, power gauge and warnings stay visible and on top.

## What is known
- Android draws Display 1 as an **800×480** canvas. The speedometer, power/charge, range and indicators are **not** in
  that canvas; the cluster adds them.
- Honda's own navigation layouts use a base panel of **584×268** (an inner panel of 531×195 at 27,21). The current
  map is **584×192 at y=20** inside it. 800-wide factory artwork also exists, with an unknown role.
- How much of the canvas the cluster shows, and whether it masks or overlays it, has **not been measured**.
- Door Open is shown over the map in the current geometry (verified).

## Plan
1. Finish stability and compatibility checks for the current map.
2. **Calibrated measurement**, parked and reversible: use the `eval/` rendering path to draw a numbered grid with boxes
   at 584×268, 584×215, 584×192 and 800×268; photograph the cluster and note clipping, overlap and warning stacking.
3. If the full 584×268 panel is visible, raise the map to that height (keep 584 wide) and re-test with CarPlay running.
4. Anything wider only if the measurement shows the cluster displays it, with the same warning-priority checks.

## Known issue
The cluster's advertised physical size (127×42 mm, in `gen_info_override.py`) is derived from a 174 mm / 800 px pitch
that belongs to the center screen. It should be corrected from the measurement in step 2; its effect on the iPhone's
map scaling is unknown.
