#!/bin/sh
set -eu

usage() {
  echo "usage: $0 /private/path/to/libudev-source /private/output-dir /path/to/android-ndk-r23c" >&2
  exit 2
}
[ "$#" -eq 3 ] || usage
SOURCE=$(cd "$1" && pwd -P)
OUTPUT=$2
NDK=$3
REPO=$(cd "$(dirname "$0")/.." && pwd -P)
case "$SOURCE/" in "$REPO/"*) echo "source must stay outside the public repository" >&2; exit 3;; esac
mkdir -p "$OUTPUT"
OUTPUT=$(cd "$OUTPUT" && pwd -P)
case "$OUTPUT/" in "$REPO/"*) echo "build artifacts must stay outside the public repository" >&2; exit 3;; esac
[ -f "$SOURCE/Android.mk" ] && [ -f "$SOURCE/libudev.h" ] || { echo "not a libudev source root" >&2; exit 4; }
CC="$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/armv7a-linux-androideabi17-clang"
[ -x "$CC" ] || { echo "NDK r23c API17 ARMv7 compiler not found: $CC" >&2; exit 5; }
case "$NDK" in *" "*) echo "pass NDK through the guarded no-space ClarityLinkStudio alias" >&2; exit 5;; esac
ARMV7_BASELINE='-march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=softfp'
mkdir -p "$OUTPUT/obj"
cat > "$OUTPUT/assert_shim.c" <<'EOF'
#include <android/log.h>
#include <stdlib.h>
void log_assert_failed(const char *expr, const char *file, int line, const char *func) {
  __android_log_assert(expr, "libudev", "assertion at %s:%d (%s)", file, line, func);
  abort();
}
void log_assert_failed_unreachable(const char *text, const char *file, int line, const char *func) {
  __android_log_assert("unreachable", "libudev", "%s at %s:%d (%s)", text, file, line, func);
  abort();
}
EOF
"$CC" $ARMV7_BASELINE -std=gnu99 -O2 -fPIC -I"$SOURCE" -c "$OUTPUT/assert_shim.c" -o "$OUTPUT/obj/assert_shim.o"
for name in libudev libudev-device libudev-device-private libudev-enumerate libudev-list libudev-monitor libudev-queue libudev-queue-private libudev-util utf8 strxcpyx; do
  "$CC" $ARMV7_BASELINE -std=gnu99 -O2 -fPIC -D_GNU_SOURCE -DHAVE_DECL_PIVOT_ROOT \
    -DLIBEXECDIR='"/lib"' -DSYSCONFDIR='"/etc"' -DVERSION='"151"' \
    -DSOCK_CLOEXEC=0 -ffile-prefix-map="$SOURCE"=/vendor/libudev \
    -include sys/sysmacros.h -I"$SOURCE" \
    -c "$SOURCE/$name.c" -o "$OUTPUT/obj/$name.o" 2>> "$OUTPUT/compiler-warnings.log"
done
"$CC" -shared -Wl,-soname,libudev.so -Wl,--no-undefined "$OUTPUT"/obj/*.o -llog -o "$OUTPUT/libudev.so"
file "$OUTPUT/libudev.so"
shasum -a 256 "$OUTPUT/libudev.so"
