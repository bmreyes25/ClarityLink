#!/usr/bin/env python3
"""Cross-checks native/hook.c against an archived stock jmcs (Clarity or CR-V).

Confirms the jmcs SHA-256 is a supported one, that its kFirmwares entry matches the ELF symbol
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
# jmcs sha256 -> kFirmwares entry name in hook.c
FIRMWARES = {
    "cbc7ba881648fb8ffdfcc4c1100a028345c37134a2ae3b9dff7d76572851c232": "Clarity 1.F1A2.45",
    "0eb6600ba10e2b0d2e57188c2a765e22e05ffb83109848232f8e95e0e653a638": "CR-V 1.F195.90",
}

# (kFirmwares field index, symbol, guard array, constant keeps Thumb bit)
TARGETS = [
    (0, "AirPlay_DeriveAESKeySHA512ForScreen", "kExpectDerive", False),
    (1, "AES_CTR_Init", "kExpectAesInit", True),
    (2, "AES_CTR_Update", "kExpectAesUpd", True),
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
    name = FIRMWARES.get(digest)
    if name is None:
        print(f"FAIL: jmcs sha256 {digest} is not a supported firmware")
        return 1
    e = re.search(rf'\{{"{re.escape(name)}",\s*0x([0-9a-fA-F]+)u,\s*0x([0-9a-fA-F]+)u,\s*0x([0-9a-fA-F]+)u\}}', source)
    if not e:
        print(f"FAIL: kFirmwares entry for {name} not found in hook.c")
        return 1

    symbols = symbol_values(jmcs)
    for field, symbol, guard, keeps_thumb in TARGETS:
        g = re.search(rf"{guard}\[8\] = \{{([^}}]*)\}}", source)
        if not g:
            failures.append(f"{guard} not found in hook.c")
            continue
        constant = int(e.group(field + 1), 16)
        sym = symbols.get(symbol)
        if sym is None:
            failures.append(f"{symbol} missing from symtab")
            continue
        want = sym if keeps_thumb else sym & ~1
        if constant != want:
            failures.append(f"{name} {symbol}=0x{constant:x}, symtab {symbol}=0x{sym:x} (want 0x{want:x})")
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
    print(f"PASS: hook.c offsets and firmware guard match {name} jmcs {digest[:16]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
