#!/usr/bin/env python3
"""Generate local-only ARMv7 Thumb offsets from the pinned Clarity JMCS ELF."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import sys

SYMBOLS = {
    "AirPlay_DeriveAESKeySHA512ForScreen": "CLARITY_OFF_DERIVE_SCREEN",
    "AES_CTR_Init": "CLARITY_OFF_AES_CTR_INIT",
    "AES_CTR_Update": "CLARITY_OFF_AES_CTR_UPD",
}


def fail(message):
    raise SystemExit(message)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--jmcs", required=True, type=Path)
    parser.add_argument("--expected-sha256", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--profile-output", type=Path)
    parser.add_argument("--nm", default="nm")
    args = parser.parse_args()
    if not args.jmcs.is_file():
        fail("Clarity JMCS ELF is missing")
    expected = args.expected_sha256.lower()
    if not re.fullmatch(r"[0-9a-f]{64}", expected):
        fail("expected SHA-256 must be 64 hexadecimal characters")
    digest = hashlib.sha256(args.jmcs.read_bytes()).hexdigest()
    if digest != expected:
        fail("Clarity JMCS SHA-256 differs from the independently pinned archive digest")
    try:
        result = subprocess.run([args.nm, "-n", str(args.jmcs)], check=True,
                                capture_output=True, text=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        fail("could not read JMCS symbols with nm: " + str(exc))
    found = {}
    for line in result.stdout.splitlines():
        match = re.match(r"^([0-9a-fA-F]+)\s+([Tt])\s+(\S+)\s*$", line)
        if match and match.group(3) in SYMBOLS:
            found[match.group(3)] = int(match.group(1), 16)
    missing = sorted(set(SYMBOLS) - set(found))
    if missing:
        fail("pinned JMCS is missing required text symbols: " + ", ".join(missing))
    # The exact archived 1.F1A2.45 functions were disassembled as Thumb-2.
    # The hook patch address is the even symbol address; callable function
    # pointers need the Thumb bit set for AES_CTR_Init and AES_CTR_Update.
    values = {
        "CLARITY_OFF_DERIVE_SCREEN": found["AirPlay_DeriveAESKeySHA512ForScreen"] & ~1,
        "CLARITY_OFF_AES_CTR_INIT": found["AES_CTR_Init"] | 1,
        "CLARITY_OFF_AES_CTR_UPD": found["AES_CTR_Update"] | 1,
    }
    body = ["/* Generated from the private, hash-pinned Clarity 1.F1A2.45 JMCS ELF. */",
            "#ifndef CLARITY_T111_GENERATED_OFFSETS_H",
            "#define CLARITY_T111_GENERATED_OFFSETS_H"]
    body.extend("#define %s 0x%08xu" % (name, value) for name, value in values.items())
    body.extend(["#endif", ""])
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(body), encoding="ascii")
    profile = args.profile_output or args.output.with_suffix(".profile")
    profile.parent.mkdir(parents=True, exist_ok=True)
    profile.write_text("expected_sha256=" + digest + "\n", encoding="ascii")
    # Do not print addresses or the hash into build logs.
    print("verified 1.F1A2.45 JMCS symbol profile; generated local build header")


if __name__ == "__main__":
    main()
