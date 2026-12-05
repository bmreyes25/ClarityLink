#!/usr/bin/env python3
"""Hash and byte-compare corresponding private Mitsubishi firmware artifacts."""
import argparse, hashlib, json
from pathlib import Path

def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()

def compare(civic_root, clarity_root, paths):
    rows=[]
    for rel in paths:
        relative=Path(rel)
        if relative.is_absolute() or '..' in relative.parts or not relative.parts:
            raise ValueError('unsafe artifact path')
        c=civic_root/relative; h=clarity_root/relative
        for root, path in ((civic_root,c),(clarity_root,h)):
            if not path.resolve().is_relative_to(root.resolve()):
                raise ValueError('artifact escapes root')
            if path.exists() and not path.is_file():
                raise ValueError('artifact is not a regular file')
        row={'path':rel,'civic_exists':c.is_file(),'clarity_exists':h.is_file()}
        if c.is_file(): row.update(civic_size=c.stat().st_size,civic_sha256=digest(c))
        if h.is_file(): row.update(clarity_size=h.stat().st_size,clarity_sha256=digest(h))
        row['result']=('UNAVAILABLE' if not c.is_file() or not h.is_file() else 'IDENTICAL' if row['civic_sha256']==row['clarity_sha256'] else 'DIFFERENT')
        rows.append(row)
    return rows

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--civic-root',type=Path,required=True)
    ap.add_argument('--clarity-root',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()
    paths=('system/vendor/app/CarPlay.apk','system/vendor/app/CarPlay.odex','system/vendor/app/CarPlayService.apk','system/vendor/app/CarPlayService.odex','system/vendor/app/ExternalDisplayApService.apk','system/vendor/app/ExternalDisplayApService.odex','system/vendor/app/ExternalDisplayOutService.apk','system/vendor/app/ExternalDisplayOutService.odex','system/vendor/app/VideoManagerApService.apk','system/vendor/app/VideoManagerApService.odex','system/vendor/framework/CarPlayApServiceApiLib.jar','system/vendor/framework/CarPlayApServiceApiLib.odex','system/vendor/framework/ExternalDisplayLib.jar','system/vendor/framework/ExternalDisplayLib.odex','system/vendor/framework/VideoManagerApServiceLib.jar','system/vendor/framework/VideoManagerApServiceLib.odex','system/etc/media_codecs.xml','system/etc/media_codecs_performance.xml','system/build.prop','system/vendor/build.prop')
    rows=compare(a.civic_root,a.clarity_root,paths)
    usb=Path('/Volumes/ClarityLink USB Drive').resolve()
    if not a.output.resolve().is_relative_to(usb) or not a.output.parent.resolve().is_relative_to(usb):
        ap.error('output must remain on ClarityLink USB Drive')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text(json.dumps({'schema':'claritylink-firmware-comparison-v1','artifacts':rows},indent=2)+'\n')
    print(json.dumps({'count':len(rows),'identical':sum(r['result']=='IDENTICAL' for r in rows),'different':sum(r['result']=='DIFFERENT' for r in rows),'unavailable':sum(r['result']=='UNAVAILABLE' for r in rows),'output':str(a.output)}))
if __name__=='__main__':main()
