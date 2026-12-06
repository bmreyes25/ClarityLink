#!/bin/sh
set -eu

if [ "$#" -ne 3 ]; then
  echo 'usage: extract_r7c_ffmpeg_source.sh REPOSITORY ARCHIVE DESTINATION' >&2
  exit 2
fi
repo=$1
archive=$2
destination=$3
staging="$repo/build/r7b/ffmpeg-6.1.6"

mkdir -p "$repo/build/r7b" "$(dirname -- "$destination")"
tar -xJf "$archive" -C "$repo/build/r7b"
[ -d "$staging" ] || { echo 'FFmpeg archive did not contain ffmpeg-6.1.6.' >&2; exit 3; }
mv "$staging" "$destination"
