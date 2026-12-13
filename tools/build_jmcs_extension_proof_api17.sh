#!/bin/sh
set -eu

# Build the existing project-owned SETUP and secondary-display components as
# an API17 ARM shared object. This proves compiler/ELF compatibility only; the
# callback tables are not recovered Honda ABIs and this output is not an
# installable JMCS extension.

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
repo=$(CDPATH= cd -- "$script_dir/.." && pwd -P)
studio_alias=${CLARITYLINK_STUDIO_ALIAS:-"${HOME:?HOME must identify the guarded Studio alias}/ClarityLinkStudio"}
[ -d "$studio_alias" ] || { echo 'Guarded USB ClarityLinkStudio alias is unavailable.' >&2; exit 2; }
studio=$(CDPATH= cd -- "$studio_alias" && pwd -P)
"$studio/automation/launch-workspace.sh" --check >/dev/null
case "$repo" in
  "$studio"/worktrees/*) ;;
  *) echo 'Repository is not inside the guarded USB worktrees directory.' >&2; exit 2 ;;
esac

ndk=${ANDROID_NDK_HOME:-"$studio_alias/tool-cache/android-sdk/ndk/23.2.8568313"}
revision=$(sed -n 's/^Pkg.Revision = //p' "$ndk/source.properties")
[ "$revision" = 23.2.8568313 ] || { echo "Expected NDK r23c, found $revision." >&2; exit 2; }
toolchain="$studio_alias/tool-cache/android-sdk/ndk/23.2.8568313/toolchains/llvm/prebuilt/darwin-x86_64/bin"
# NDK r23c's triple-specific wrapper expands `dirname $0` without quotes and
# breaks when Studio is on the ClarityLink USB volume (whose path has spaces).
# Invoke the same pinned NDK clang binary directly with the wrapper's target.
cc="$toolchain/clang"
readelf="$toolchain/llvm-readelf"
[ -x "$cc" ] && [ -x "$readelf" ] || { echo 'API17 ARMv7 NDK tools are unavailable.' >&2; exit 2; }

out=${1:-"$repo/build/jmcs-extension-proof-api17"}
case "$out" in
  /*) ;;
  *) out="$repo/$out" ;;
esac
out=$(python3 -B -c 'from pathlib import Path; import sys; print(Path(sys.argv[1]).resolve())' "$out")
case "$out" in
  "$studio"/*) ;;
  *) echo 'Output directory must resolve inside the guarded USB Studio.' >&2; exit 2 ;;
esac
mkdir -p "$out"
export TMPDIR="$studio_alias/t/cl41"
export TMP="$TMPDIR" TEMP="$TMPDIR"
mkdir -p "$TMPDIR"

cat > "$out/exports.map" <<'EOF'
CL_JMCS_NATIVE_41 {
  global:
    cl_honda_setup_bridge_call;
    cl_honda_setup_bridge_complete;
    cl_honda_setup_bridge_delivery;
    cl_honda_setup_bridge_parent_ended;
    cl_info_copy_session_displays_with_owner_context;
    cl_info_copy_lab_server_info;
    cl_info_encode_lab_response;
    cl_receiver_display_set_lab_max_fps;
    cl_receiver_display_state_init;
    cl_receiver_display_begin_session;
    cl_receiver_display_set_capabilities;
    cl_receiver_display_set_geometry;
    cl_receiver_display_register_secondary;
    cl_receiver_display_withdraw_secondary;
    cl_receiver_display_end_session;
  local: *;
};
EOF

native="$repo/src/claritylink-jmcs/native"
"$cc" --target=armv7a-linux-androideabi17 -mcpu=cortex-a9 -mthumb \
  -mfloat-abi=softfp -mfpu=vfpv3-d16 -std=c11 -O2 -fPIC \
  -fno-strict-aliasing -Wall -Wextra -Werror -shared \
  -Wl,--no-undefined -Wl,--version-script="$out/exports.map" \
  -Wl,-soname,libcl_jmcs_native_41_proof.so \
  -I"$native" "$native/setup_dispatch.c" \
  "$native/honda_setup_bridge.c" "$native/honda_cflite_adapter.c" \
  "$native/honda_setup_transport.c" "$native/info_augmentation.c" \
  "$native/receiver_display_state.c" \
  -o "$out/libcl_jmcs_native_41_proof.so"

"$readelf" -h -A -d --dyn-syms -V -r \
  "$out/libcl_jmcs_native_41_proof.so" > "$out/elf-report.txt"
"$cc" --target=armv7a-linux-androideabi17 -mcpu=cortex-a9 -mthumb \
  -mfloat-abi=softfp -mfpu=vfpv3-d16 -std=c11 -O1 -fPIE \
  -ffunction-sections -fdata-sections -fno-strict-aliasing \
  -Wall -Wextra -Werror -Wl,--gc-sections -Wl,--no-undefined -pie \
  -I"$native" "$repo/tests/jmcs/native/api17_dlopen_probe.c" \
  "$repo/tests/jmcs/native/arm_info_harness.c" \
  -L"$out" -Wl,--no-as-needed -lcl_jmcs_native_41_proof -ldl \
  -o "$out/api17_producer_runtime_probe"
"$readelf" -h -d --dyn-syms -r "$out/api17_producer_runtime_probe" \
  > "$out/probe-elf-report.txt"
shasum -a 256 "$out/libcl_jmcs_native_41_proof.so" > "$out/SHA256SUMS"
shasum -a 256 "$out/api17_producer_runtime_probe" >> "$out/SHA256SUMS"
printf 'API17 ARMv7 shared object and producer runtime probe built at %s\n' "$out"
cat "$out/SHA256SUMS"
