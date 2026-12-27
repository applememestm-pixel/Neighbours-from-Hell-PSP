#!/usr/bin/env python3
"""Create a PRIVATE v40 folder from your own previously prepared v37/v38/v39 data.
No network; no embedded game resources; never alters the input directory.
This is an upgrader, not a complete original-PC disc installer.
"""
import argparse, hashlib, json, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KNOWN = {
    'd7649ead64a13b160bc7ff241a4e54519128d9442e50072cc775f81a9f567b0b', # v37
    '71bdc4d8b697e8b10c63d4db067366cef3c79c3f74c031b75c17800b901471c6', # v38/v39
    '858ab5257facb593e7c6bbb3493df8b177fdd5b75c4e1fbee0394a5c4a5c6e1f', # v40
}
EXPECTED_EXE = '37487b6f0f9ea52650f302c133b56f23f53d3c577f00a33e38bc221ceb15740b'
EXPECTED_PBP = '858ab5257facb593e7c6bbb3493df8b177fdd5b75c4e1fbee0394a5c4a5c6e1f'

def digest(b): return hashlib.sha256(b).hexdigest()
def split(b):
    if len(b)<40 or b[:4]!=b'\0PBP': raise ValueError('invalid PBP')
    offsets=struct.unpack('<8I',b[8:40]); starts=offsets+(len(b),)
    if starts[0]!=40 or sorted(starts)!=list(starts): raise ValueError('invalid section offsets')
    return b[:8],[b[i:j] for i,j in zip(starts,starts[1:])]
def pack(header, sections):
    offsets=[]; p=40
    for s in sections: offsets.append(p); p+=len(s)
    return header+struct.pack('<8I',*offsets)+b''.join(sections)

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('base',type=Path,help='Your own original local prepared v37/v38/v39 PSP game folder')
    ap.add_argument('output',type=Path,help='New private output directory, must not exist')
    ap.add_argument('--font-dir',type=Path,default=Path('/usr/share/fonts/noto'),help='Directory containing NotoSans-Regular.ttf and NotoSans-Bold.ttf')
    a=ap.parse_args(); base=a.base.resolve(); out=a.output.resolve()
    if out.exists() or base==out or base in out.parents: ap.error('output must be a new directory outside base')
    if not (base/'EBOOT.PBP').is_file(): ap.error('base EBOOT.PBP missing')
    old=(base/'EBOOT.PBP').read_bytes()
    if digest(old) not in KNOWN: ap.error('base PBP is not a verified v37/v38/v39/v40 version')
    for p in ('assets_converted','runtime_data'):
        if not (base/p).is_dir(): ap.error(f'missing prepared local data: {p}')
    header, sections=split(old); _, new=split((ROOT/'binary/EBOOT.PBP').read_bytes())
    if any(new[i] for i in (1,2,3,4,5,7)) or digest(new[6])!=EXPECTED_EXE: ap.error('asset-free executable verification failed')
    sections[6]=new[6]; merged=pack(header,sections)
    if digest(merged)!=EXPECTED_PBP: ap.error('rebuilt local XMB package does not match v40')
    manifest=json.loads((ROOT/'tools/upgrader-manifest.json').read_text())['files']
    for f in manifest:
        if f['path']=='EBOOT.PBP': continue
        p=base/f['path']; oldsha=f['old_sha256']; newsha=f['new_sha256']
        if p.exists() and digest(p.read_bytes()) not in (oldsha,newsha): ap.error(f'unknown local file version: {f["path"]}')
        if oldsha and not p.exists(): ap.error(f'missing local file: {f["path"]}')
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.nfh-local-',dir=out.parent) as t:
        work=Path(t)/'NFH'; work.mkdir()
        # Copy ONLY runtime data from the owner's own local preparation.
        for name in ('assets_converted','runtime_data','audio'):
            if (base/name).is_dir(): shutil.copytree(base/name,work/name)
        (work/'EBOOT.PBP').write_bytes(merged)
        delta=Path(t)/'delta';delta.mkdir()
        subprocess.run([sys.executable,str(ROOT/'tools/make_selector_atlases.py'),str(base),str(delta)],check=True)
        # v39 and newer already have the localized credit art.
        todo=[f for f in manifest if f['old_sha256'] and f['path']!='EBOOT.PBP' and digest((base/f['path']).read_bytes())!=f['new_sha256']]
        if todo:
            subprocess.run([sys.executable,str(ROOT/'tools/render_credits.py'),str(base),str(delta),'--font-dir',str(a.font_dir)],check=True)
        for f in manifest:
            if f['path']=='EBOOT.PBP': continue
            path=f['path']; dest=work/path; src=delta/path
            if src.exists():
                dest.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dest)
            if not dest.exists(): raise RuntimeError(f'missing generated file: {path}')
            if digest(dest.read_bytes())!=f['new_sha256']:
                raise RuntimeError(f'output mismatch: {path}; use tested Pillow/fonts and exact local original data (nothing installed)')
        # Move the verified staged folder into place only after all tests succeed.
        work.rename(out)
    print(f'Private local v40 assembled successfully: {out}')
    print('Do not redistribute the output directory; it contains your own game materials.')
if __name__=='__main__': main()
