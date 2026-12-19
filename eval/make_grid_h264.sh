#!/bin/bash
# Calibration clip for measuring how much of Display 1 the Clarity cluster actually shows.
# 584x214 (the factory nav page, the largest window the module allows; x264 needs an even
# height), static: black background, a dark-grey line every 10 px,
# yellow every 50 px, thick white every 100 px, a red outline of the current map window
# (0,20 584x192) and a magenta 20x20 anchor at 290,110. Play it with
#   CLIP=build/grid_584x214.h264 ./eval/run_render_eval.sh 60 30
# after pushing a calibration np_style.cfg (map window 0,0 584x214, fades 0), then compare a
# photo of the cluster with `screencap -d 1` of the same frame.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
W=584; H=214
OUT=build/grid_${W}x${H}.h264
ffmpeg -hide_banner -loglevel error -y \
    -f lavfi -i "color=c=black:s=${W}x${H}:r=30" -t 70 \
    -vf "drawgrid=w=10:h=10:t=1:c=0x505050,drawgrid=w=50:h=50:t=1:c=yellow,drawgrid=w=100:h=100:t=3:c=white,drawbox=x=0:y=20:w=584:h=192:c=red:t=2,drawbox=x=290:y=110:w=20:h=20:c=magenta:t=fill" \
    -c:v libx264 -profile:v baseline -level 3.1 -pix_fmt yuv420p \
    -x264-params "keyint=300:min-keyint=300:scenecut=0:bframes=0:ref=1:slices=1" \
    -f h264 "$OUT"
ffprobe -v error -count_frames -show_entries stream=width,height,nb_read_frames -of default=nw=1 "$OUT"
