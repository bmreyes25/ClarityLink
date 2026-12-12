# Development setup

ClarityLink combines Python analysis and tests, a JavaScript offline simulator, and Android/API 17 source and build tools. Not every toolchain is needed for documentation or host-only work.

1. Clone the repository and read [current status](../status/current.md) and [contribution guidance](../../CONTRIBUTING.md).
2. For the configured host suite, create an isolated `.venv` and install the exact test dependency set with the commands below. No global Python packages are changed.
3. For API 17 builds, use the pinned toolchain below or follow the relevant milestone report and [tools guide](../../tools/README.md). Record tool versions and artifact hashes.
4. Keep generated outputs, private captures, credentials, firmware, and personal data out of Git.

## Reproducible Python test environment

From the repository root (including when the checkout path contains spaces):

```sh
python3 -m venv .venv
.venv/bin/python -m pip install --disable-pip-version-check -r requirements-test.txt
PYTHON=.venv/bin/python ./tools/run_tests.sh
```

`requirements-test.txt` pins direct and transitive Python test dependencies.
The environment and runner outputs are ignored by Git; remove `.venv` to
recreate it. Python 3.12 or newer is supported. Node.js and FFmpeg remain
separate system prerequisites described in the [test guide](../development/testing.md).

## Maintainer USB API 17 / ARMv7 toolchain

The ClarityLink Studio maintainer environment verified on 2026-12-06 uses these existing USB-drive components:

- Android SDK: `ClarityLinkStudio/tool-cache/android-sdk`
- SDK platform: `platforms/android-17` (API 17)
- Android build tools: `36.1.0`
- Android NDK: r23c, revision `23.2.8568313`
- ARMv7 API 17 compiler: `armv7a-linux-androideabi17-clang` / `clang++`
- Java: Temurin `17.0.21+9`
- Runtime ABI: `armeabi-v7a`
- Native target: `armv7a-linux-androideabi17`

Set the explicit paths from the mounted ClarityLink USB Drive:

```sh
export CL_STUDIO_ROOT='/Volumes/ClarityLink USB Drive/ClarityLinkStudio'
export ANDROID_SDK_ROOT="$CL_STUDIO_ROOT/tool-cache/android-sdk"
export ANDROID_HOME="$ANDROID_SDK_ROOT"
export ANDROID_NDK_HOME="$ANDROID_SDK_ROOT/ndk/23.2.8568313"
export JAVA_HOME="$CL_STUDIO_ROOT/tool-cache/java17/jdk-17.0.21+9/Contents/Home"
export PATH="$JAVA_HOME/bin:$ANDROID_SDK_ROOT/platform-tools:$ANDROID_SDK_ROOT/build-tools/36.1.0:$PATH"
```

The checked API 17 platform is `$ANDROID_SDK_ROOT/platforms/android-17/android.jar`; the compiler is under `$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/darwin-x86_64/bin/`. Build the ARMv7 native library and compile/package its API 17 laboratory APK with:

```sh
./tools/build_r7c_android_api17_armv7.sh
R7C2_SDK_ROOT="$ANDROID_SDK_ROOT" \
R7C2_BUILD_TOOLS_VERSION=36.1.0 \
R7C2_ABI=armeabi-v7a \
JAVAC="$JAVA_HOME/bin/javac" \
KEYTOOL="$JAVA_HOME/bin/keytool" \
./tools/build_r7c2_test_apk.sh
```

These commands keep downloads, intermediates, and build products under the worktree's ignored `build/` directory on the USB drive. The native build pins FFmpeg 6.1.6 and checks its release archive digest. Earlier ARMv7/API 17 build and synthetic runtime evidence is recorded in the linked reports; compiling an APK alone does not establish runtime or Honda compatibility.

The optional x86 API 17 helper is not part of the Honda ARMv7 target. On this mounted path, its FFmpeg configure invocation does not preserve spaces in the absolute NDK compiler path and fails before the x86 build. Do not substitute API 21 and describe it as API 17. Defer that optional x86 runner repair until it is needed.

CI does not run Honda tests, live iPhone tests, or ADB/emulator operations. See [safety and vehicle testing](../safety/vehicle-testing.md) before proposing any such work.
