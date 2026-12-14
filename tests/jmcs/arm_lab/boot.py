"""Boot a disposable probe overlay on a trusted private ARM lab initramfs."""
import argparse
import gzip
from pathlib import Path
import subprocess
import tempfile

INIT = """#!/bin/sh
export PATH=/usr/bin:/bin:/system/bin LD_LIBRARY_PATH=/vendor/lib:/system/lib
bb=/bin/busybox
fail() { echo LAB_FAILED; exec $bb poweroff -f; }
$bb mount -t proc proc /proc || fail
$bb mount -t devtmpfs devtmpfs /dev || fail
$bb mount -t sysfs sysfs /sys || fail
$bb mkdir -p /dev/binderfs
$bb mount -t binder -o stats=global binder /dev/binderfs || fail
/system/bin/binder_probe || fail
$bb touch /dev/binder
$bb mount -o bind /dev/binderfs/binder /dev/binder || fail
$bb ifconfig lo 127.0.0.1 up || fail
$bb ifconfig dummy0 192.0.2.1 netmask 255.255.255.0 up || fail
/qualify dummy0 || fail
echo LAB_COMPLETE
exec $bb poweroff -f
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("kernel", "initrd", "probe", "output"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    args.output.mkdir()
    with tempfile.TemporaryDirectory(dir=args.output) as work:
        for name, data in (("lab-init", INIT.encode()), ("qualify", args.probe.read_bytes())):
            path = Path(work) / name
            path.write_bytes(data)
            path.chmod(0o755)
        overlay = subprocess.run(["cpio", "-o", "-H", "newc"], cwd=work,
                                 input=b"lab-init\nqualify\n", stdout=subprocess.PIPE,
                                 check=True).stdout
    image = args.output / "lab.gz"
    image.write_bytes(args.initrd.read_bytes() + gzip.compress(overlay, mtime=0))
    log = args.output / "console.log"
    with log.open("wb") as stream:
        subprocess.run(["qemu-system-arm", "-M", "virt", "-cpu", "cortex-a15",
                        "-m", "512M", "-nic", "none", "-display", "none",
                        "-monitor", "none", "-serial", "stdio", "-no-reboot",
                        "-kernel", str(args.kernel), "-initrd", str(image),
                        "-append", "console=ttyAMA0 rdinit=/lab-init panic=1"],
                       stdin=subprocess.DEVNULL, stdout=stream, stderr=subprocess.STDOUT,
                       timeout=60, check=True)
    data = log.read_bytes()
    for marker in (b"QEMU_NET_BINDER_QUALIFY_PASS", b"LAB_COMPLETE", b"Power down"):
        if marker not in data:
            raise SystemExit(f"Missing {marker!r}. Inspect private console log")
    print("Isolated ARM network, Binder and shutdown passed")


if __name__ == "__main__":
    main()
