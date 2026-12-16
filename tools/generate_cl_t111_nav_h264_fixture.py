#!/usr/bin/env python3
"""Generate independent Annex-B H.264 access-unit fixtures using FFmpeg."""
import argparse, pathlib, subprocess, tempfile

def nals(data):
    starts, i = [], 0
    while i + 3 <= len(data):
        if data[i:i+3] == b"\0\0\1": starts.append((i,3)); i += 3
        elif i + 4 <= len(data) and data[i:i+4] == b"\0\0\0\1": starts.append((i,4)); i += 4
        else: i += 1
    return [data[p+k:(starts[j+1][0] if j+1 < len(starts) else len(data))].rstrip(b"\0")
            for j,(p,k) in enumerate(starts)]

def main():
    ap=argparse.ArgumentParser(); ap.add_argument("output",type=pathlib.Path); ap.add_argument("--ffmpeg",default="ffmpeg")
    a=ap.parse_args(); a.output.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="cl-t111-h264-") as d:
        path=pathlib.Path(d)/"fixture.h264"
        subprocess.run([a.ffmpeg,"-hide_banner","-loglevel","error","-f","lavfi","-i",
            "testsrc=size=160x96:rate=10","-frames:v","8","-pix_fmt","yuv420p","-c:v","libx264",
            "-preset","ultrafast","-tune","zerolatency","-x264-params",
            "aud=1:keyint=4:min-keyint=4:scenecut=0","-f","h264",str(path)],check=True)
        stream=nals(path.read_bytes())
    units=[]; current=[]; config=[]
    for nal in stream:
        kind=nal[0]&31
        if kind==9 and current: units.append(current); current=[]
        if kind in (7,8): config.append(nal)
        if kind!=9: current.append(nal)
    if current: units.append(current)
    if not any((x[0]&31)==7 for x in config) or not any((x[0]&31)==8 for x in config) or len(units)<4:
        raise SystemExit("fixture lacks SPS/PPS or expected access units")
    pack=lambda items:b"".join(b"\0\0\0\1"+x for x in items)
    (a.output/"codec-config.h264").write_bytes(pack(config))
    for i,unit in enumerate(units): (a.output/("frame-%02d.h264"%i)).write_bytes(pack(unit))
    idrs=sum(any((x[0]&31)==5 for x in u) for u in units)
    ps=sum(any((x[0]&31)==1 for x in u) for u in units)
    if not idrs or not ps: raise SystemExit("fixture must contain IDR and predictive frames")
    print("fixture_frames=%d idr_frames=%d predictive_frames=%d"%(len(units),idrs,ps))
if __name__=="__main__": main()
