# ARMv7 network and Binder guest

This is an offline QEMU test. No Android device, host network backend or vehicle is required. Keep the initramfs, console, executables and build products on private storage. Never boot an untrusted image.

## Resume the December 14 checkpoint

Gemini's macOS build was still running at takeover with 2,357 objects. It completed the ARM link and compressed image without intervention. Check for another gmake first. The USB-backed case-sensitive APFS image is `gemini-engineering/builds/kernel-build.sparseimage`. Reuse the mounted source and output. Never run prepare on an existing build. Use a fresh output path for each run.

The tested host used Apple Silicon, GNU make and GNU sed, Homebrew LLVM and LLD 23.1.6, OpenSSL 3, NDK r23c, Python 3, BSD cpio and QEMU 11.1.2. Set STUDIO to the private USB studio root. From the repository root run

```sh
export ANDROID_NDK_HOME="$STUDIO/tool-cache/android-sdk/ndk/23.2.8568313"
lab=tests/jmcs/arm_lab
run=$(mktemp -d "$STUDIO/recovery-archives/arm-lab-XXXXXX")
sh "$lab/build.sh" /Volumes/cl_kernel_build "$run/build"
(cd "$run/build" && shasum -a 256 -c SHA256SUMS)
base="$STUDIO/gemini-engineering/working-copies/qemu_init_diag/initrd-lo-diag.gz"
python3 "$lab/boot.py" "$run/build/zImage" "$base" "$run/build/qualify" "$run/boot"
```

The trusted private input supplies BusyBox, API17 Bionic and the existing binderfs device creator. Confirm its provenance with the archive owner. The runner appends a separate compressed initramfs and selects its own init. It never calls the archived init. It verifies Binder protocol 7 using an independent ioctl, exchanges UDP and TCP data on loopback, checks flags, a nonzero link address and the synthetic IPv4 address on dummy0, then requires kernel power-down. A timeout or missing marker fails the run. This does not exercise a physical link, virtio throughput, a full Binder service transaction or an accessory session.

## Reproduction inputs

For a fresh reproduction only, use a space-free case-sensitive root containing a disposable src tree from upstream Linux 6.18.60. The tar.xz SHA-256 is `3c2f44ef6acc021a7ad444d9a2e6ec1ef488ff09368793d0004a6080f69d621e`. Supply the original ARM virt config from the private startup-state-06 baseline. Its digest and the three upstream input digests are enforced by prepare.py.

```sh
python3 "$lab/prepare.py" "$fresh_root" "$baseline/linux-6.18.60-armv7-virt.config"
```

Then substitute that root in build.sh. The zero-context patch is only for the verified files. Android Binder is built with 32-bit IPC. The host module tool isolates Darwin's UUID typedef and the initramfs writer uses its existing read/write fallback on Darwin. Host ELF definitions are generated locally from the pinned NDK and Linux UAPI, plus host-only byte swaps, types and relocation definitions. No target libc headers are replaced. The network fragment promotes the required dependencies to built-ins so the guest does not load incompatible external modules.

## Evidence

The generated headers, three edited files and config matched the interrupted environment byte for byte. The incremental build reproduced the same 8,544,768-byte image. Independent cold rebuilding was not tested. Kernel release `6.18.60-cl-honda-binder-v7-net`, config SHA-256 `d1344de75fa6843d06bfd8139c32adcba477c15092595856980dfbd3a4a757dc`, zImage SHA-256 `7e3e9478a0f02429e30ca571bef0b94eb2769766c22326c10cb2dd51c9150aba`. Fresh builds can differ with timestamps and host metadata. Keep the original output and build logs. No kernel binary is distributed here.

The separately reviewed private startup comparison used the same isolated guest, stock service manager and unchanged receiver. At two and eight seconds the process and Binder, dispatch and audio workers were present. This reproduces application progress only. No client or factory services were simulated.

## Integration checks

With the USB API17 SDK as ANDROID_HOME, Java 17 on PATH and the NDK above, run `bash tools/test_r7c_java_api17.sh`. Set CL_IMP_03_SDK_ROOT to ANDROID_HOME and CL_IMP_03_BUILD_TOOLS_VERSION to 36.1.0. Use a new direct child of build named cl-imp-03- followed by a unique suffix for CL_IMP_03_BUILD_DIR. Run `sh tools/build_cl_imp_03_apks.sh` and `bash tools/build_cl_t111_texture_host_integration_test_apk.sh "$run/texture"`. Keep all outputs private.

For the separate preserved Android emulator, use `python3 tools/legacy_api17_armv7_lab.py start --timeout 420` only in the isolated lab with no devices attached. Set CL_JMCS_API17_ARM_RUNTIME_SERIAL to its verified emulator serial. Run `python3 -m pytest -q tests/jmcs/native -rs` and `bash tools/run_tests.sh`. Stop the owned guest with the same lab tool's stop command. ADB is unnecessary for the QEMU network test.

The consolidation run passed 15 native tests including the explicit emulator producer. Seven optional preload and PlayPort cases skipped. The Java runner passed ten suites and both builds produced four signed test APKs in total. The warning checks exercise a synthetic host only. No APK was deployed.
