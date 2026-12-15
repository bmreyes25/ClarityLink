#!/usr/bin/env python3
"""Add a Clarity Type111 display while preserving an actual primary descriptor."""
import argparse
import plistlib

CLARITY_SECONDARY_UUID = "3f4e2d14-8fa0-4f5d-bcdc-4efb2eb0dc81"


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--in", dest="inp", required=True,
                   help="Exact Clarity /info binary plist with its primary display")
    p.add_argument("--out", dest="out", required=True)
    p.add_argument("--width", type=int, required=True, help="Encoded/logical Type111 width")
    p.add_argument("--height", type=int, required=True, help="Encoded/logical Type111 height")
    p.add_argument("--width-mm", type=int, required=True, help="Measured physical viewport width")
    p.add_argument("--height-mm", type=int, required=True, help="Measured physical viewport height")
    p.add_argument("--fps", type=int, required=True)
    p.add_argument("--view-x", type=int, default=0)
    p.add_argument("--view-y", type=int, default=0)
    p.add_argument("--safe-x", type=int, required=True)
    p.add_argument("--safe-y", type=int, required=True)
    p.add_argument("--safe-w", type=int, required=True)
    p.add_argument("--safe-h", type=int, required=True)
    args = p.parse_args()

    values = (args.width, args.height, args.width_mm, args.height_mm, args.fps,
              args.safe_w, args.safe_h)
    if any(value <= 0 for value in values):
        p.error("video, physical, frame-rate, and safe-area sizes must be positive")
    if (args.view_x < 0 or args.view_y < 0 or args.safe_x < 0 or args.safe_y < 0 or
            args.view_x + args.width > 800 or args.view_y + args.height > 480 or
            args.safe_x + args.safe_w > args.width or args.safe_y + args.safe_h > args.height):
        p.error("Clarity logical bounds or safe area exceed the 800x480 Display 1 mode")

    with open(args.inp, "rb") as stream:
        info = plistlib.load(stream)
    if not isinstance(info, dict):
        p.error("/info root must be a dictionary")
    displays = info.get("displays")
    if not isinstance(displays, list) or not displays:
        p.error("/info has no exact primary display descriptor; refusing to invent one")
    if any(not isinstance(display, dict) for display in displays):
        p.error("/info contains a malformed display descriptor")
    if any(display.get("uuid") == CLARITY_SECONDARY_UUID for display in displays):
        p.error("Clarity Type111 UUID already exists in /info")

    displays.append({
        "features": 0,
        "widthPixels": args.width,
        "heightPixels": args.height,
        "widthPhysical": args.width_mm,
        "heightPhysical": args.height_mm,
        "maxFPS": args.fps,
        "uuid": CLARITY_SECONDARY_UUID,
        "initialURL": "maps:/car/instrumentcluster/map",
        "viewAreas": [{
            "originXPixels": args.view_x,
            "originYPixels": args.view_y,
            "widthPixels": args.width,
            "heightPixels": args.height,
            "safeArea": {
                "originXPixels": args.safe_x,
                "originYPixels": args.safe_y,
                "widthPixels": args.safe_w,
                "heightPixels": args.safe_h,
            },
        }],
    })
    with open(args.out, "wb") as stream:
        plistlib.dump(info, stream, fmt=plistlib.FMT_BINARY)
    print("Wrote Clarity Type111 override; preserved %d original display descriptor(s)" %
          (len(displays) - 1))


if __name__ == "__main__":
    main()
