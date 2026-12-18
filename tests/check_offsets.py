#!/usr/bin/env python3
"""Cross-checks native/hook.c against the archived Clarity jmcs.

Confirms the jmcs SHA-256, that each OFF_* constant matches the ELF symbol
table (Thumb bit handling included), and that each kExpect* guard array equals
the bytes at that address. Usage: check_offsets.py [path/to/jmcs.stock.bin]
"""
import hashlib
import os
import shutil
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_JMCS = os.environ.get("CLARITYLINK_JMCS", "")
READELF = os.path.join(os.environ["LLVM_BIN"], "llvm-readelf") if os.environ.get("LLVM_BIN") else (shutil.which("llvm-readelf") or "llvm-readelf")
EXPECTED_SHA256 = "cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232"

# (define name, symbol, guard array, constant keeps Thumb bit)
TARGETS = [
    ("OFF_DERIVE_SCREEN", "AirPlay_DeriveAESKeySHA512ForScreen", "kExpectDerive", False),
    ("OFF_AES_CTR_INIT", "AES_CTR_Init", "kExpectAesInit", True),
    ("OFF_AES_CTR_UPD", "AES_CTR_Update", "kExpectAesUpd", True),
]


def symbol_values(jmcs):
    out = subprocess.run([READELF, "-s", jmcs], check=True, capture_output=True, text=True).stdout
    values = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) >= 8 and parts[3] == "FUNC":
            values[parts[-1]] = int(parts[1], 16)
    return values


def main():
    jmcs = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_JMCS
    if not jmcs or not os.path.isfile(jmcs):
        print("SKIP: set CLARITYLINK_JMCS to your head unit's stock jmcs binary to run this check")
        return 0
    source = open(os.path.join(HERE, "..", "src", "native", "hook.c")).read()
    data = open(jmcs, "rb").read()
    failures = []

    digest = hashlib.sha256(data).hexdigest()
    if digest != EXPECTED_SHA256:
        failures.append(f"jmcs sha256 {digest} != {EXPECTED_SHA256}")

    symbols = symbol_values(jmcs)
    for define, symbol, guard, keeps_thumb in TARGETS:
        m = re.search(rf"#define {define}\s+0x([0-9a-fA-F]+)u", source)
        g = re.search(rf"{guard}\[8\] = \{{([^}}]*)\}}", source)
        if not m or not g:
            failures.append(f"{define}/{guard} not found in hook.c")
            continue
        constant = int(m.group(1), 16)
        sym = symbols.get(symbol)
        if sym is None:
            failures.append(f"{symbol} missing from symtab")
            continue
        want = sym if keeps_thumb else sym & ~1
        if constant != want:
            failures.append(f"{define}=0x{constant:x}, symtab {symbol}=0x{sym:x} (want 0x{want:x})")
        addr = sym & ~1  # first LOAD segment: vaddr == file offset
        guard_bytes = bytes(int(x, 16) for x in g.group(1).split(","))
        if data[addr:addr + 8] != guard_bytes:
            failures.append(f"{guard} {guard_bytes.hex()} != file bytes {data[addr:addr + 8].hex()}")
        if not keeps_thumb and addr % 4:
            failures.append(f"{symbol} not 4-byte aligned; ldr.w pc,[pc,#0] patch would misread")
        print(f"{symbol:38s} symtab=0x{sym:08x} hook.c=0x{constant:08x} bytes={data[addr:addr + 8].hex()}")

    if failures:
        print("FAIL:\n  " + "\n  ".join(failures))
        return 1
    print("PASS: hook.c offsets and firmware guard match Clarity jmcs " + EXPECTED_SHA256[:16])
    return 0


if __name__ == "__main__":
    sys.exit(main())
