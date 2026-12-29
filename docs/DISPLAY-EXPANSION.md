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

## Measured 2026-12-18

A calibration grid (`eval/make_grid_h264.sh`, played with `CLIP=build/grid_584x214.h264 eval/run_render_eval.sh`)
was photographed on the cluster and compared with `screencap -d 1`. Display 1 is 800×480; the cluster shows only
part of the 584×215 nav page:

- x ≈ 38–543 along the bottom; the speedometer arc trims the top corners (≈ 68–525 in the top rows);
- the whole page height down to y = 214;
- above y ≈ 18 the middle is covered by the speed digits (only the left and right ends of rows 0–18 show).

The Civic geometry (584×192 at y = 20) therefore loses 20–35 px on each side. Smaller frames were tried on the car
(504×196 at x = 40 and 452×196 at x = 70, y = 18, plus a wider safe area) and rejected: Apple Maps places street
labels on the map itself, anchored to the road, so they reach the frame edge at any size and the safe area does not
move them. The default stays **584×192 at y = 20**. Nothing above row 0 exists to use: Display 1 starts there and the cluster draws the arc above it.

## Turn card (2026-12-29)

With `--view map-card` Apple Maps adds its turn-by-turn card. It cannot be placed freely: iOS lays it out at the top of
the safe area. With the map's safe area (x 20, width 544) it was a 242 px card at x 26, partly hidden by the cluster, and
had no room for the street name. With x 62, width 464 iOS switches to a wide card (x 68-520) with the full
instruction and the car marker below it. The safe area does move the card and marker, though not the street labels.
