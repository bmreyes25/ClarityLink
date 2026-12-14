"""One-time host preparation for a fresh macOS ARM lab source copy only."""
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent


def verify(path, digest):
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Unexpected input revision: {path.name}")


def main():
    root = Path(sys.argv[1]).resolve()
    src = root / "src"
    host = root / "host-include"
    config = Path(sys.argv[2])
    if (root / "out").exists() or host.exists():
        raise SystemExit("Existing lab detected. Use build.sh for incremental builds")
    ndk = Path(os.environ["ANDROID_NDK_HOME"]) / "toolchains/llvm/prebuilt/darwin-x86_64/sysroot/usr/include"
    verify(ndk / "elf.h", "f78c97c40011d83d32fabe22c2ce826075bd376167844c64da5bae2033b5920c")
    verify(config, "34fc533d04b0dbdbef754c2662c7097b9befaf4afdc33c567916f8b94646039d")
    verify(src / "drivers/android/Makefile", "372d0be7d7552f8979568b93e1c0e761761c10ac952b8a4885e6216860154771")
    verify(src / "scripts/mod/file2alias.c", "a498965061e8c93156225412b047165561a81e776d7c7a06068c409761f3c3fe")
    verify(src / "usr/gen_init_cpio.c", "7e45a03ac8d0416a794c3be20cce24d23cc6fadbfc1e9e18ef6edd5f408eaaca")
    host.mkdir()
    for folder in ("asm", "bits", "linux"):
        (host / folder).mkdir()
    (host / "asm/auxvec.h").touch()
    for name in ("auxvec", "elf_arm", "elf_arm64", "elf_x86", "elf_x86_64"):
        shutil.copyfile(ndk / f"bits/{name}.h", host / f"bits/{name}.h")
    for name in ("elf", "elf-em", "auxvec"):
        shutil.copyfile(src / f"include/uapi/linux/{name}.h", host / f"linux/{name}.h")
    (host / "byteswap.h").write_text("""#pragma once
#include <libkern/OSByteOrder.h>
#define bswap_16(x) OSSwapInt16(x)
#define bswap_32(x) OSSwapInt32(x)
#define bswap_64(x) OSSwapInt64(x)
""")
    (host / "linux/types.h").write_text("""#pragma once
#include <stdint.h>
typedef uint8_t  __u8;
typedef int8_t   __s8;
typedef uint16_t __u16;
typedef int16_t  __s16;
typedef uint32_t __u32;
typedef int32_t  __s32;
typedef uint64_t __u64;
typedef int64_t  __s64;
typedef __u16 __le16;
typedef __u16 __be16;
typedef __u32 __le32;
typedef __u32 __be32;
typedef __u64 __le64;
typedef __u64 __be64;
typedef __u16 __sum16;
typedef __u32 __wsum;
""")
    # The pinned UAPI already defines version records. Avoid duplicate typedefs.
    lines = (ndk / "elf.h").read_text().splitlines(keepends=True)
    for first, last in ((133, 141), (143, 146), (148, 156), (158, 161)):
        lines[first - 1] = "/* " + lines[first - 1]
        lines[last - 1] = lines[last - 1].rstrip() + " */\n"
    lines[30] = """#include <stdint.h>
#include <linux/types.h>
#ifndef __WORDSIZE
#define __WORDSIZE 64
#endif
"""
    (host / "elf.h").write_text("".join(lines) + "\n" + (HERE / "host-elf.inc").read_text())
    subprocess.run(["patch", "-p0", "-i", HERE / "kernel.patch"], cwd=src, check=True)
    overrides = dict(line.split("=", 1) for line in (HERE / "network.config").read_text().splitlines())
    result = []
    for line in config.read_text().splitlines():
        key = line.partition("=")[0]
        result.append(key + "=" + overrides.pop(key) if key in overrides else line)
    if overrides:
        raise SystemExit("Unmatched kernel options")
    (root / "out").mkdir()
    (root / "out/.config").write_text("\n".join(result) + "\n")


if __name__ == "__main__":
    main()
