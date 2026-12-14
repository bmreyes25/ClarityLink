#!/bin/sh
# Incremental ARMv7 QEMU build on Apple Silicon. Never clean an existing out/.
set -eu
root=${1:?supply the case-sensitive lab mount}
dest=${2:?supply a fresh private output path}
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case "$root" in /*" "*|[!/]*) echo "Use an absolute space-free mount" >&2; exit 2;; esac
export PATH="/opt/homebrew/opt/gnu-sed/libexec/gnubin:/opt/homebrew/opt/llvm/bin:$PATH"
test -f "$root/out/.config"
test -f "$root/host-include/elf.h"
grep -qx 'ccflags-y += -DBINDER_IPC_32BIT' "$root/src/drivers/android/Makefile"
umask 077
mkdir "$dest"
clang --version > "$dest/toolchain.txt"
ld.lld --version >> "$dest/toolchain.txt"
gmake -C "$root/src" O="$root/out" ARCH=arm LLVM=1 LLVM_IAS=1 \
  HOSTCFLAGS="-I$root/host-include -I/opt/homebrew/opt/openssl@3/include -D__linux_types_h -DO_LARGEFILE=0" \
  HOSTLDFLAGS="-L/opt/homebrew/opt/openssl@3/lib" -j"${JOBS:-12}" zImage > "$dest/build.log" 2>&1
while IFS= read -r option; do
  grep -Fxq "$option" "$root/out/.config" || { echo "Missing $option" >&2; exit 1; }
done < "$here/network.config"
cp "$root/out/.config" "$dest/kernel.config"
cp "$root/out/arch/arm/boot/zImage" "$dest/zImage"
"${ANDROID_NDK_HOME:?}/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang" \
  --target=armv7a-linux-androideabi17 -mthumb -fPIE -pie -Wall -Wextra -Werror \
  "$here/qemu_net_binder_qualify.c" -o "$dest/qualify"
(cd "$dest" && shasum -a 256 zImage kernel.config qualify > SHA256SUMS)
