#!/usr/bin/env python3
"""Tests hook.c's keyed bplist reader (used for the SETUP1 override) by
compiling the functions straight out of native/hook.c, plus the template
byte positions for eventPort/timingPort."""
import os
import plistlib
import random
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HOOK = open(os.path.join(ROOT, "src", "native", "hook.c")).read()


def extract(start, end):
    i = HOOK.index(start)
    return HOOK[i:HOOK.index(end, i)]


@unittest.skipUnless(shutil.which("cc"), "host C compiler required")
class SetupReplyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.mkdtemp()
        reader = extract("#define BP_TRAILER 32", "static int mem_find(")
        src = os.path.join(cls.tmp, "h.c")
        with open(src, "w") as f:
            f.write("#include <stdint.h>\n#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\n")
            f.write(reader)
            f.write("""
int main(int c, char **v) { static uint8_t b[65536]; (void)c;
  FILE *f = fopen(v[1], "rb"); size_t n = fread(b, 1, sizeof b, f); fclose(f);
  uint64_t val = 0; size_t k = 0; int r;
  if (strcmp(v[2], "@sid") == 0) r = bplist_stream_connection_id(b, n, &val);
  else r = bplist_dict_get_uint(b, n, v[2], &val, &k);
  printf("%d %llu %zu\\n", r, (unsigned long long)val, k); return 0; }
""")
        cls.exe = os.path.join(cls.tmp, "h")
        subprocess.run(["cc", "-O1", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-o", cls.exe, src],
                       check=True)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.tmp)

    def query(self, data, key):
        path = os.path.join(self.tmp, "in.bin")
        with open(path, "wb") as f:
            f.write(data)
        out = subprocess.run([self.exe, path, key], check=True, capture_output=True, text=True).stdout.split()
        return int(out[0]), int(out[1]), int(out[2])

    def test_reads_ports_in_either_key_order(self):
        for d in ({"timingPort": 50002, "eventPort": 50001}, {"eventPort": 50001, "timingPort": 50002}):
            raw = plistlib.dumps(d, fmt=plistlib.FMT_BINARY)
            self.assertEqual(self.query(raw, "eventPort"), (0, 50001, 2))
            self.assertEqual(self.query(raw, "timingPort"), (0, 50002, 2))

    def test_small_and_large_int_encodings(self):
        raw = plistlib.dumps({"eventPort": 200, "timingPort": 7010}, fmt=plistlib.FMT_BINARY)
        self.assertEqual(self.query(raw, "eventPort")[:2], (0, 200))
        self.assertEqual(self.query(raw, "timingPort")[:2], (0, 7010))

    def test_extra_keys_reported(self):
        raw = plistlib.dumps({"eventPort": 1, "timingPort": 2, "streams": []}, fmt=plistlib.FMT_BINARY)
        self.assertEqual(self.query(raw, "eventPort")[2], 3)  # hook.c requires exactly 2

    def test_missing_key_and_garbage_rejected(self):
        raw = plistlib.dumps({"timingPort": 2}, fmt=plistlib.FMT_BINARY)
        self.assertEqual(self.query(raw, "eventPort")[0], -1)
        rng = random.Random(1)
        good = plistlib.dumps({"eventPort": 50001, "timingPort": 50002}, fmt=plistlib.FMT_BINARY)
        for _ in range(300):  # truncations and byte flips must never crash (ASan/UBSan)
            b = bytearray(good[: rng.randrange(len(good) + 1)])
            for _ in range(rng.randrange(4)):
                if b:
                    b[rng.randrange(len(b))] = rng.randrange(256)
            self.query(bytes(b), "eventPort")

    def test_stream_connection_id(self):
        for sid in (5, 0x1234567890ABCDEF, 2**64 - 5):
            req = {"streams": [{"type": 111, "uuid": "0b60dd42-8596-4d5d-bf4f-42feeef1ea4e",
                                "streamConnectionID": sid}]}
            self.assertEqual(self.query(plistlib.dumps(req, fmt=plistlib.FMT_BINARY), "@sid")[:2], (0, sid))
        neg = {"streams": [{"streamConnectionID": -5, "type": 111}]}
        self.assertEqual(self.query(plistlib.dumps(neg, fmt=plistlib.FMT_BINARY), "@sid")[:2], (0, 2**64 - 5))
        self.assertEqual(self.query(plistlib.dumps({"streams": []}, fmt=plistlib.FMT_BINARY), "@sid")[0], -1)
        rng = random.Random(2)
        good = plistlib.dumps({"streams": [{"type": 111, "streamConnectionID": 99}]}, fmt=plistlib.FMT_BINARY)
        for _ in range(300):
            b = bytearray(good[: rng.randrange(len(good) + 1)])
            for _ in range(rng.randrange(4)):
                if b:
                    b[rng.randrange(len(b))] = rng.randrange(256)
            self.query(bytes(b), "@sid")

    def test_template_positions(self):
        m = re.search(r"kSetup1Template\[124\] = \{([^}]*)\}", HOOK)
        t = bytearray(int(x, 16) for x in m.group(1).replace("\n", "").split(",") if x.strip())
        t[78], t[79], t[81], t[82] = 0xC3, 0x51, 0x1B, 0x62
        self.assertEqual(plistlib.loads(bytes(t)),
                         {"enabledFeatures": ["altScreen", "viewAreas"], "eventPort": 50001, "timingPort": 7010})


if __name__ == "__main__":
    unittest.main(verbosity=2)
