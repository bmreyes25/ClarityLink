#!/usr/bin/env python3
"""Public-safety gate: scans every tracked file before publication.

Successor to the research-phase tools/check_public_safety.py (rules PS001-PS007
kept; that gate ran via pull_request_target and never started). Additions:
PS011 private IPv4 / MAC addresses, PS012 mounted-volume paths, PS013 values known
to have leaked in early history (matched by SHA-256, so the values are not stored
here). Matched values are never printed. Run `--self-test` to prove every rule
still fires; `--messages A..B` scans commit messages in that range as well.
"""
import hashlib
import re
import subprocess
import sys
from pathlib import Path

MAX_BYTES = 1024 * 1024
FORBIDDEN_SUFFIXES = {
    ".apk", ".aab", ".dex", ".odex", ".oat", ".vdex", ".art", ".so", ".dylib", ".dll", ".exe", ".elf", ".o",
    ".a", ".img", ".bin", ".rom", ".fw", ".tar", ".tgz", ".gz", ".bz2", ".xz", ".zip", ".7z", ".rar", ".jar",
    ".war", ".pcap", ".pcapng", ".dump", ".raw", ".core", ".keystore", ".jks", ".p12", ".pfx", ".pem", ".key",
    ".der", ".crt", ".cer", ".mp4", ".mov", ".avi", ".mkv", ".db", ".sqlite", ".sqlite3", ".h264",
}
IMAGE_SUFFIXES = {".png", ".jpg", ".jpeg", ".gif", ".webp", ".ico", ".svg"}
RESTRICTED_PARTS = {
    "captures", "private-captures", "acquisition", "extracted", "decompiled", "decompiled-clean", "deodexed",
    "firmware", "vendor-dumps", "raw-evidence", "evidence", "smali", "dumps", "private", "results",
}
MAGICS = (
    b"\x7fELF", b"\xca\xfe\xba\xbe", b"\xfe\xed\xfa\xce", b"\xfe\xed\xfa\xcf", b"\xcf\xfa\xed\xfe",
    b"\xce\xfa\xed\xfe", b"MZ", b"dex\n", b"PK\x03\x04", b"\x1f\x8b", b"BZh", b"\xfd7zXZ", b"7z\xbc\xaf",
    b"SQLite format 3", b"bplist00", b"\xd4\xc3\xb2\xa1", b"\xa1\xb2\xc3\xd4", b"\x0a\x0d\x0d\x0a", b"ANDROID!",
)
SECRETS = [re.compile(p) for p in (
    rb"gh[pousr]_[A-Za-z0-9]{30,}", rb"github_pat_[A-Za-z0-9_]{30,}",
    rb"-----BEGIN (?:RSA |EC |DSA |OPENSSH |ENCRYPTED |PGP )?PRIVATE KEY", rb"AKIA[0-9A-Z]{16}",
    rb"ASIA[0-9A-Z]{16}", rb"xox[abprs]-[A-Za-z0-9-]{10,}", rb"AIza[0-9A-Za-z_\-]{35}", rb"sk-[A-Za-z0-9]{32,}",
    rb"eyJ[A-Za-z0-9_-]{10,}\.eyJ[A-Za-z0-9_-]{10,}\.[A-Za-z0-9_-]{10,}",
)]
VIN = re.compile(rb"(?<![A-Za-z0-9])[A-HJ-NPR-Z0-9]{17}(?![A-Za-z0-9])")
VIN_YEAR = set(b"ABCDEFGHJKLMNPRSTVWXY123456789")
PRIVATE_PATH = re.compile(
    rb"(?:/Users/|/home/|C:\\Users\\)(?!Shared\b|Public\b|runner\b|user\b|username\b|you\b|<|\{|\$|\*|\.\.)"
    rb"[A-Za-z][A-Za-z0-9._-]{2,}")
PRIVATE_IP = re.compile(rb"(?<![\d.])(?:10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01])|192\.168)\.\d{1,3}\.\d{1,3}(?![\d.])")
MAC = re.compile(rb"(?<![0-9A-Fa-f:])(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}(?![0-9A-Fa-f:])")
VOLUME = re.compile(rb"/Volumes/[A-Za-z0-9]")
# SHA-256 of lower-cased tokens that leaked in early history (accepted, not rewritten; see the
# private security audit record). The last entry is the self-test token.
KNOWN_LEAKED = {
    "50c30d5b162d718294cbdcd8e755bee02f06c7920dda1f03ba44f729ee40f036",
    "9e8c7223394464a5fbe4a578fe6ded4e77970b977ae26f478c421d9323565855",
}
TOKEN = re.compile(rb"[A-Za-z0-9._-]{4,}")
RULES = {
    "PS001": "forbidden file extension", "PS002": "opaque binary content", "PS003": "oversize file",
    "PS004": "credential or private key pattern", "PS005": "VIN-like identifier",
    "PS006": "absolute path naming a local account", "PS007": "restricted research directory",
    "PS011": "private IPv4 or MAC address", "PS012": "mounted-volume path",
    "PS013": "value known to have leaked before",
}
TEXT_RULES = ("PS004", "PS005", "PS006", "PS011", "PS012", "PS013")


def scan(path: str, data: bytes) -> list:
    found = []
    suffix = Path(path).suffix.lower()
    if suffix in FORBIDDEN_SUFFIXES:
        found.append(("PS001", 0))
    if suffix not in IMAGE_SUFFIXES and (b"\x00" in data[:8192] or data.startswith(MAGICS)):
        found.append(("PS002", 0))
    if len(data) > MAX_BYTES:
        found.append(("PS003", 0))
    if RESTRICTED_PARTS & set(path.split("/")[:-1]):
        found.append(("PS007", 0))
    if b"\x00" in data[:8192]:
        return found
    for n, line in enumerate(data.split(b"\n"), 1):
        if any(p.search(line) for p in SECRETS):
            found.append(("PS004", n))
        for m in VIN.finditer(line):
            v = m.group(0)
            if (re.search(rb"[A-Z]", v) and re.search(rb"[0-9]", v) and v[9] in VIN_YEAR
                    and (v[8:9].isdigit() or v[8:9] == b"X") and not re.fullmatch(rb"[0-9A-F]{17}", v)):
                found.append(("PS005", n))
        if PRIVATE_PATH.search(line):
            found.append(("PS006", n))
        if PRIVATE_IP.search(line) or MAC.search(line):
            found.append(("PS011", n))
        if VOLUME.search(line):
            found.append(("PS012", n))
        if any(hashlib.sha256(t.lower()).hexdigest() in KNOWN_LEAKED for t in TOKEN.findall(line)):
            found.append(("PS013", n))
    return found


def self_test() -> int:
    # Literals are split so this file does not trip its own gate.
    samples = {
        "PS001": ("a/key.keystore", b"x"), "PS002": ("a/blob.txt", b"\x7fELF\x01"),
        "PS003": ("a/big.txt", b"a" * (MAX_BYTES + 1)), "PS004": ("a.txt", b"-----BEGIN RSA " + b"PRIVATE KEY"),
        "PS005": ("a.txt", b"vin 1HGCM8263" + b"3A004352"), "PS006": ("a.txt", b"cd /Use" + b"rs/somebody/x"),
        "PS007": ("captures/a.txt", b"x"), "PS011": ("a.txt", b"adb connect 192." + b"168.1.20:5555"),
        "PS012": ("a.txt", b"cd /Vol" + b"umes/USB/x"), "PS013": ("a.txt", b"user CL-selftest-" + b"exposed here"),
    }
    bad = [r for r, (p, d) in samples.items() if r not in {x[0] for x in scan(p, d)}]
    clean = scan("docs/a.md", b"export HU=<HU_IP>:5555 at /Users/<you> or $HOME; 0b60dd42-8596-4d5d-bf4f-42feeef1ea4e")
    if bad or clean:
        print(f"FAIL: self-test missed {bad} or flagged clean sample {clean}")
        return 1
    print(f"PASS: self-test, all {len(samples)} rules fire and the clean sample passes")
    return 0


def scan_messages(root: Path, rev_range: str) -> int:
    """Text rules over commit messages and author identities in rev_range (A..B)."""
    log = subprocess.run(["git", "log", "--format=%H%x00%an <%ae>%n%B%x00", rev_range], cwd=root, check=True,
                         capture_output=True).stdout.split(b"\0")
    problems = 0
    for sha, body in zip(log[0::2], log[1::2]):
        for rule, line in scan("COMMIT_MSG", body):
            if rule in TEXT_RULES:
                print(f"{rule} commit {sha.strip().decode()[:12]} message line {line} {RULES[rule]} (value withheld)")
                problems += 1
    count = len(log) // 2
    if problems:
        print(f"FAIL: {problems} finding(s) in commit messages")
        return 1
    print(f"PASS: public-safety gate, {count} commit message(s) clean in {rev_range}")
    return 0


def main() -> int:
    if "--self-test" in sys.argv:
        return self_test()
    root = Path(__file__).resolve().parent.parent
    if "--messages" in sys.argv:
        return scan_messages(root, sys.argv[sys.argv.index("--messages") + 1])
    files = subprocess.run(["git", "ls-files", "-z"], cwd=root, check=True, capture_output=True).stdout.split(b"\0")
    problems = 0
    for raw in filter(None, files):
        path = raw.decode()
        full = root / path
        if full.is_symlink() or not full.is_file():
            print(f"PS002 {path}: not a regular file"); problems += 1; continue
        for rule, line in scan(path, full.read_bytes()):
            print(f"{rule} {path}:{line} {RULES[rule]} (value withheld)"); problems += 1
    if problems:
        print(f"FAIL: {problems} public-safety finding(s)")
        return 1
    print(f"PASS: public-safety gate, {len([f for f in files if f])} tracked files clean")
    return 0


if __name__ == "__main__":
    sys.exit(main())
