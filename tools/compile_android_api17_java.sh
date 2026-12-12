#!/bin/sh
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
: "${ANDROID_HOME:?Set ANDROID_HOME to an Android SDK with platforms/android-17/android.jar}"
jar="$ANDROID_HOME/platforms/android-17/android.jar"
[ -f "$jar" ] || { echo "Missing API17 android.jar: $jar" >&2; exit 2; }
out="$repo/build/r7c/java-api17"
rm -rf "$out"
mkdir -p "$out" "$repo/build/r7c"
javac_cmd=${JAVAC:-javac}
jar_cmd=${JAR:-jar}
(
  cd "$repo"
  find android/src/main/java -name '*.java' -print > build/r7c/java-sources.txt
  find src/claritylink-renderer/android-api17 -name '*.java' -print >> build/r7c/java-sources.txt
  "$javac_cmd" -source 1.7 -target 1.7 -Xlint:all -bootclasspath "$jar" \
    -d "$out" @build/r7c/java-sources.txt
  "$jar_cmd" --create --file "$repo/build/r7c/claritylink-android-api17.jar" \
    --date=1980-01-01T00:00:02Z -C "$out" .
)
echo "Compiled API17 adapter classes to $out"
