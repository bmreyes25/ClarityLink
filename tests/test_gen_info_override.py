#!/usr/bin/env python3
"""Tests for scripts/gen_info_override.py, including a round trip through the
real patch_live_hid_uuids() C function extracted from native/hook.c."""
import contextlib
import io
import os
import plistlib
import shutil
import subprocess
import sys
import tempfile
import types
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "src", "scripts"))
import gen_info_override as gen  # noqa: E402

MAIN = gen.MAIN_SCREEN_UUID
HID = ["11111111-aaaa-4bbb-8ccc-000000000001",
       "22222222-aaaa-4bbb-8ccc-000000000002",
       "33333333-aaaa-4bbb-8ccc-000000000003"]


def stock_info(hids=HID):
    """Shape of a one-screen jmcs /info reply (values are synthetic)."""
    return {
        "displays": [{"uuid": MAIN, "widthPixels": 800, "heightPixels": 480,
                      "widthPhysical": 154, "heightPhysical": 92, "maxFPS": 30, "features": 3}],
        "hidDevices": [{"uuid": u, "name": n} for u, n in zip(hids, ("Touch Screen", "Hard buttons", "Telephony", "Knob"))],
        "model": "MY16ADA",
    }


def args(**kw):
    base = dict(width=584, height=192, fps=30, view="map", safe_x=20, safe_y=10, safe_w=544, safe_h=172,
                main_fps=None, main_w_mm=None, main_h_mm=None)
    base.update(kw)
    return types.SimpleNamespace(**base)


class GeometryTests(unittest.TestCase):
    def test_defaults_valid(self):
        gen.validate_geometry(args())

    def test_safe_area_outside_view_rejected(self):
        with self.assertRaises(ValueError):
            gen.validate_geometry(args(safe_x=100, safe_w=544))

    def test_odd_dimensions_rejected(self):
        with self.assertRaises(ValueError):
            gen.validate_geometry(args(height=191))

    def test_physical_size_from_clarity_edid(self):
        d = gen.build_cluster_display(args())
        self.assertEqual((d["widthPhysical"], d["heightPhysical"]), (127, 42))


class OverrideTests(unittest.TestCase):
    def test_adds_cluster_display_and_keeps_main(self):
        info = stock_info()
        out = gen.build_override(info, args())
        self.assertEqual(out["displays"][0], info["displays"][0])
        self.assertEqual(out["displays"][1]["uuid"], gen.ALT_SCREEN_UUID)
        self.assertEqual(out["displays"][1]["initialURL"], "maps:/car/instrumentcluster/map")
        self.assertEqual(len(info["displays"]), 1, "input must not be mutated")

    def test_cluster_view_selects_what_the_iphone_draws(self):
        urls = {view: gen.build_override(stock_info(), args(view=view))["displays"][1]["initialURL"]
                for view in ("map", "map-card", "card")}
        self.assertEqual(urls, {"map": "maps:/car/instrumentcluster/map",
                                "map-card": "maps:/car/instrumentcluster",
                                "card": "maps:/car/instrumentcluster/instructioncard"})

    def test_layout_follows_the_view_unless_given(self):
        def layout(*extra):
            a = gen.parse_args(["--in", "a", "--out", "b", *extra])
            gen.validate_geometry(a)
            return a.width, a.height, a.safe_x, a.safe_y, a.safe_w, a.safe_h
        self.assertEqual(layout(), (584, 192, 20, 10, 544, 172))
        self.assertEqual(layout("--view", "map-card"), (800, 262, 319, 14, 400, 234))
        self.assertEqual(layout("--view", "map-card", "--safe-x", "0"), (800, 262, 0, 14, 400, 234))

    def test_cluster_view_defaults_to_map_and_rejects_unknown(self):
        self.assertEqual(gen.parse_args(["--in", "a", "--out", "b"]).view, "map")
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            gen.parse_args(["--in", "a", "--out", "b", "--view", "other"])

    def test_lower_cluster_fps_is_advertised_and_main_untouched(self):
        info = stock_info()
        out = gen.build_override(info, args(fps=20))
        self.assertEqual(out["displays"][1]["maxFPS"], 20)
        self.assertEqual(out["displays"][0], info["displays"][0])

    def test_main_overrides_only_when_requested(self):
        out = gen.build_override(stock_info(), args(main_fps=60))
        self.assertEqual(out["displays"][0]["maxFPS"], 60)
        self.assertEqual(out["displays"][0]["widthPhysical"], 154)

    def test_rejects_already_dual(self):
        info = stock_info()
        info["displays"].append({"uuid": gen.ALT_SCREEN_UUID})
        with self.assertRaises(ValueError):
            gen.build_override(info, args())

    def test_rejects_foreign_main_screen(self):
        info = stock_info()
        info["displays"][0]["uuid"] = "00000000-0000-0000-0000-000000000000"
        with self.assertRaises(ValueError):
            gen.build_override(info, args())

    def test_too_many_session_uuids_rejected(self):
        raw = plistlib.dumps(stock_info(HID + ["44444444-aaaa-4bbb-8ccc-000000000004"]),
                             fmt=plistlib.FMT_BINARY)
        with self.assertRaises(ValueError):
            gen.placeholder_map(raw)


@unittest.skipUnless(shutil.which("cc"), "host C compiler required")
class HookRoundTripTests(unittest.TestCase):
    """Generate from a capture, then apply hook.c's own patch with new live UUIDs."""

    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        src = open(os.path.join(ROOT, "src", "native", "hook.c")).read()
        start = src.index("static void patch_live_hid_uuids(")
        end = src.index("\n}\n", start) + 3
        harness = os.path.join(cls.tmp, "harness.c")
        with open(harness, "w") as f:
            f.write("#include <stdint.h>\n#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\n")
            f.write(src[start:end])
            f.write("""
static size_t slurp(const char *p, uint8_t *b, size_t n){FILE*f=fopen(p,"rb");size_t r=fread(b,1,n,f);fclose(f);return r;}
int main(int c,char**v){static uint8_t o[65536],v2[65536];(void)c;
size_t ol=slurp(v[1],o,sizeof o),vl=slurp(v[2],v2,sizeof v2);
patch_live_hid_uuids(o,ol,v2,vl);FILE*f=fopen(v[3],"wb");fwrite(v2,1,vl,f);fclose(f);return 0;}
""")
        cls.exe = os.path.join(cls.tmp, "harness")
        subprocess.run(["cc", "-O1", "-Wall", "-o", cls.exe, harness], check=True)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def test_live_hid_uuids_restored(self):
        captured = os.path.join(self.tmp, "orig.bin")
        override = os.path.join(self.tmp, "override.bin")
        live = os.path.join(self.tmp, "live.bin")
        patched = os.path.join(self.tmp, "patched.bin")
        with open(captured, "wb") as f:
            plistlib.dump(stock_info(), f, fmt=plistlib.FMT_BINARY)
        rc = gen.main(["--in", captured, "--out", override])
        self.assertEqual(rc, 0)
        with open(override, "rb") as f:
            self.assertNotIn(HID[0].encode(), f.read())

        new_hids = ["aaaaaaaa-1111-4222-8333-00000000000a",
                    "bbbbbbbb-1111-4222-8333-00000000000b",
                    "cccccccc-1111-4222-8333-00000000000c"]
        with open(live, "wb") as f:
            plistlib.dump(stock_info(new_hids), f, fmt=plistlib.FMT_BINARY)
        subprocess.run([self.exe, live, override, patched], check=True)
        with open(patched, "rb") as f:
            result = plistlib.load(f)
        self.assertEqual([h["uuid"] for h in result["hidDevices"]], new_hids)
        self.assertEqual(result["displays"][0]["uuid"], MAIN)
        self.assertEqual(result["displays"][1]["uuid"], gen.ALT_SCREEN_UUID)


if __name__ == "__main__":
    unittest.main(verbosity=2)
