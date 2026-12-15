#!/bin/sh
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
"$repo/tools/compile_android_api17_java.sh"
jar="$ANDROID_HOME/platforms/android-17/android.jar"
out="$repo/build/r7c/java-api17"
mkdir -p "$out/test"
"${JAVAC:-javac}" -source 1.7 -target 1.7 -Xlint:all -bootclasspath "$jar" -classpath "$out" \
  -d "$out/test" \
  "$repo/android/src/test/java/org/claritylink/android/OfflinePolicyTest.java" \
  "$repo/android/src/test/java/org/claritylink/android/HondaStyleHostModelTest.java" \
  "$repo/android/src/test/java/org/claritylink/android/Yuv420FrameAdapterTest.java" \
  "$repo/android/src/test/java/org/claritylink/android/Api17DecoderStarvationTest.java" \
  "$repo/android/src/test/java/org/claritylink/android/IndependentDisplayWindowPrecedenceTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/DecodedFrameTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/DiagnosticFrameSourceTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/SimulatedExternalDisplayCompositorTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/NavigationLayoutTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/NavigationUpdateTest.java" \
  "$repo/android/src/test/java/org/claritylink/renderer/FrameDispatchGateTest.java"
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.android.OfflinePolicyTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.android.HondaStyleHostModelTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.android.Yuv420FrameAdapterTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.android.Api17DecoderStarvationTest
"${JAVA:-java}" -cp "$out/test:$out:$jar" org.claritylink.android.IndependentDisplayWindowPrecedenceTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.renderer.DecodedFrameTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.renderer.DiagnosticFrameSourceTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.renderer.SimulatedExternalDisplayCompositorTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.renderer.NavigationUpdateTest
"${JAVA:-java}" -cp "$out/test:$out" org.claritylink.renderer.FrameDispatchGateTest
"${JAVA:-java}" -cp "$out/test:$out:$jar" org.claritylink.renderer.NavigationLayoutTest
