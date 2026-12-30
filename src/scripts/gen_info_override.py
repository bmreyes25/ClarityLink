#!/usr/bin/env python3
"""Builds cp_info_override.bin for the Clarity from the jmcs /info dump.

Adds a second CarPlay display (Type111 instrument-cluster map) to the binary
plist that the Clarity's stock jmcs returns for GET /info. hook.c serves the
result only on sessions where the iPhone offers updateSessionRequest.

Clarity defaults vs. the Civic upstream:
  * cluster stream 584x192 (same panel as the Civic and HondaHack's
    584x191 casting view in the 584x215 nav page); the Clarity cluster hides
    20-35 px at each side (measured 2026-12-18, docs/DISPLAY-EXPANSION.md), but
    smaller frames did not help because Apple Maps' street labels follow the map
  * safe area keeps 20 px side margins and 10 px top/bottom; views with the turn card use
    their own layout (LAYOUTS)
  * physical size scaled from the Clarity Display 1 EDID pitch (584x192 -> 127x42 mm)
    (800 px = 174 mm -> 0.2175 mm/px)
  * 30 fps by default: two concurrent Tegra decoders were only shown at
    28/30 frames with factory CarPlay disconnected; raise with --fps 60, or
    lower to 15/20/24 to cut decrypt, decode and USB load (issue #234; whether
    the iPhone honours a cap below 30 is to be measured on the car)
  * there is no left-hand media panel on the Clarity build
  * the main display (Type110) entry is left exactly as jmcs reports it
    unless --main-* options are given
  * the session-specific UUIDs (hidDevices etc.) captured in the dump are
    replaced with the three placeholder UUIDs that hook.c looks for, in the
    same byte order hook.c scans the live response, so the live values are
    patched back in on every connection (upstream shipped Civic values as
    the placeholders, which a Clarity capture never contains)
"""
import argparse
import plistlib
import re
import sys

CLUSTER_FPS_CHOICES = (15, 20, 24, 30, 60)
ALT_SCREEN_UUID = "0b60dd42-8596-4d5d-bf4f-42feeef1ea4e"  # hook.c matches this in SETUP
MAIN_SCREEN_UUID = "e5f7a68d-7b0f-4305-984b-974f677a150b"  # Clarity jmcs primary screen
# What Apple Maps draws on the cluster. The iPhone offers these views (undocumented by Apple).
CLUSTER_VIEWS = {
    "map": "maps:/car/instrumentcluster/map",
    "map-card": "maps:/car/instrumentcluster",
    "card": "maps:/car/instrumentcluster/instructioncard",
}
# Must equal kPlaceholders in native/hook.c patch_live_hid_uuids().
HOOK_PLACEHOLDERS = (
    "fb77efe3-9dc1-4744-94d3-8071c8d6711d",
    "2ab11530-c340-4de5-b667-25a7580b44b7",
    "4dc534e3-a846-4ab5-a307-9cd0aa04a4ca",
)
# bplist ASCII string of length 36: 0x5f marker, 0x10 int byte, 0x24 = 36.
BPLIST_UUID = re.compile(rb"\x5f\x10\x24([0-9A-Fa-f]{8}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{4}-[0-9A-Fa-f]{12})")
# Default layout per view. The unit always shows the stream in a 584x192 window, so a larger stream makes
# everything Apple Maps draws smaller. The card is laid out inside the safe area, which ends at about x 525 of
# the window because the cluster trims the top corners (chosen on the car, 2026-12-29).
LAYOUT_KEYS = ("width", "height", "safe_x", "safe_y", "safe_w", "safe_h")
MAP_LAYOUT = (584, 192, 20, 10, 544, 172)
CARD_LAYOUT = (800, 262, 319, 14, 400, 234)
LAYOUTS = {"map": MAP_LAYOUT, "map-card": CARD_LAYOUT, "card": CARD_LAYOUT}
EDID_MM_PER_PX = 174.0 / 800.0
MIN_SIDE = 16
MAX_WIDTH = 800
MAX_HEIGHT = 480


def parse_args(argv):
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("--in", dest="inp", required=True, help="cp_info_orig.bin dumped by hook.c")
    p.add_argument("--out", dest="out", required=True, help="output cp_info_override.bin")
    p.add_argument("--width", type=int, help="layout defaults depend on --view")
    p.add_argument("--height", type=int)
    p.add_argument("--fps", type=int, default=30, choices=CLUSTER_FPS_CHOICES)
    p.add_argument("--view", default="map", choices=tuple(CLUSTER_VIEWS),
                   help="map only, map with the turn-by-turn card, or the card alone")
    p.add_argument("--safe-x", type=int)
    p.add_argument("--safe-y", type=int)
    p.add_argument("--safe-w", type=int)
    p.add_argument("--safe-h", type=int)
    p.add_argument("--main-fps", type=int, choices=(30, 60), help="override main display maxFPS")
    p.add_argument("--main-w-mm", type=int, help="override main display widthPhysical")
    p.add_argument("--main-h-mm", type=int, help="override main display heightPhysical")
    a = p.parse_args(argv)
    given = {k: v for k, v in vars(a).items() if v is not None}
    return argparse.Namespace(**{**vars(a), **dict(zip(LAYOUT_KEYS, LAYOUTS[a.view])), **given})


def validate_geometry(a):
    if not (MIN_SIDE <= a.width <= MAX_WIDTH and MIN_SIDE <= a.height <= MAX_HEIGHT):
        raise ValueError(f"cluster size {a.width}x{a.height} outside {MIN_SIDE}..{MAX_WIDTH}x{MAX_HEIGHT}")
    if a.width % 2 or a.height % 2:
        raise ValueError("cluster width and height must be even for H.264 4:2:0")
    if a.safe_x < 0 or a.safe_y < 0 or a.safe_w < MIN_SIDE or a.safe_h < MIN_SIDE:
        raise ValueError("safe area must be non-negative and at least 16 px each side")
    if a.safe_x + a.safe_w > a.width or a.safe_y + a.safe_h > a.height:
        raise ValueError("safe area must lie inside the cluster view")


def build_cluster_display(a):
    return {
        "features": 0,
        "widthPixels": a.width,
        "heightPixels": a.height,
        "widthPhysical": round(a.width * EDID_MM_PER_PX),
        "heightPhysical": round(a.height * EDID_MM_PER_PX),
        "maxFPS": a.fps,
        "uuid": ALT_SCREEN_UUID,
        "initialURL": CLUSTER_VIEWS[a.view],
        "viewAreas": [{
            "originXPixels": 0,
            "originYPixels": 0,
            "widthPixels": a.width,
            "heightPixels": a.height,
            "safeArea": {
                "originXPixels": a.safe_x,
                "originYPixels": a.safe_y,
                "widthPixels": a.safe_w,
                "heightPixels": a.safe_h,
            },
        }],
    }


def live_uuid_order(raw):
    """UUID strings in the order hook.c's patch_live_hid_uuids() meets them."""
    found = [m.group(1).decode() for m in BPLIST_UUID.finditer(raw)]
    return [u for u in found if u != MAIN_SCREEN_UUID]


def placeholder_map(raw):
    order = live_uuid_order(raw)
    if len(order) > len(HOOK_PLACEHOLDERS):
        raise ValueError(f"/info has {len(order)} session UUIDs; hook.c patches only "
                         f"{len(HOOK_PLACEHOLDERS)}: {order}")
    if len(set(order)) != len(order):
        raise ValueError(f"duplicate UUID strings in /info make hook.c's mapping ambiguous: {order}")
    if any(u in HOOK_PLACEHOLDERS for u in order):
        raise ValueError("input already contains hook placeholders; pass the original jmcs dump")
    return dict(zip(order, HOOK_PLACEHOLDERS))


def substitute(value, mapping):
    """Returns a copy of value with mapped strings replaced (no mutation)."""
    if isinstance(value, str):
        return mapping.get(value, value)
    if isinstance(value, list):
        return [substitute(v, mapping) for v in value]
    if isinstance(value, dict):
        return {k: substitute(v, mapping) for k, v in value.items()}
    return value


def build_override(info, a):
    """Returns a new /info dict; the input dict is not modified."""
    displays = info.get("displays")
    if not isinstance(displays, list) or len(displays) != 1:
        raise ValueError(f"expected exactly one display from stock jmcs, found {displays!r:.80}")
    main = dict(displays[0])
    if main.get("uuid") != MAIN_SCREEN_UUID:
        raise ValueError(f"main display uuid {main.get('uuid')} is not the Clarity jmcs screen")
    overrides = {"maxFPS": a.main_fps, "widthPhysical": a.main_w_mm, "heightPhysical": a.main_h_mm}
    main.update({k: v for k, v in overrides.items() if v is not None})
    return {**info, "displays": [main, build_cluster_display(a)]}


def main(argv=None):
    a = parse_args(argv)
    try:
        validate_geometry(a)
        with open(a.inp, "rb") as f:
            raw = f.read()
        info = plistlib.loads(raw)
        mapping = placeholder_map(raw)
        out = substitute(build_override(info, a), mapping)
    except (ValueError, plistlib.InvalidFileException) as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    data = plistlib.dumps(out, fmt=plistlib.FMT_BINARY)
    if len(data) >= 16384:
        print("error: override exceeds hook.c's 16 KiB buffer", file=sys.stderr)
        return 1
    with open(a.out, "wb") as f:
        f.write(data)
    for placeholder in mapping.values():
        if data.count(placeholder.encode()) != 1:
            print(f"error: placeholder {placeholder} must occur exactly once", file=sys.stderr)
            return 1
    print(f"Wrote {a.out}: {len(data)} bytes, cluster {a.view} {a.width}x{a.height}@{a.fps} "
          f"safe {a.safe_x},{a.safe_y},{a.safe_w},{a.safe_h}, "
          f"{len(mapping)} session UUIDs -> hook placeholders")
    return 0


if __name__ == "__main__":
    sys.exit(main())
