#!/bin/sh
set -eu
repo=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
java_home=${JAVA_HOME:-"$HOME/.local/toolchains/temurin-17.0.20.1+1-aarch64/jdk-17.0.20.1+1/Contents/Home"}
export JAVA_HOME="$java_home" PATH="$java_home/bin:$PATH"
tmp=$(mktemp -d "${TMPDIR:-/tmp}/cl-t111-nav-tests.XXXXXX")
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 "$repo/tools/generate_cl_t111_nav_h264_fixture.py" "$tmp/fixture"
mkdir "$tmp/classes"
javac -source 1.7 -target 1.7 -Xlint:all -d "$tmp/classes" \
  "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/NavigationStreamState.java" \
  "$repo/android/cl-t111-nav-app/java/org/claritylink/android/nav/H264StartupQueue.java" \
  "$repo/android/cl-t111-nav-app/test/org/claritylink/android/nav/NavigationVideoSessionTest.java" \
  "$repo/android/cl-t111-nav-app/test/org/claritylink/android/nav/H264StartupQueueTest.java"
java -cp "$tmp/classes" org.claritylink.android.nav.H264StartupQueueTest "$tmp/fixture"
