#!/usr/bin/env python3
"""Offline upgrade from the verified v40 local preparation. No original game files shipped."""
import argparse, hashlib, json, shutil, struct, subprocess, sys, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parent.parent
BASE_SHA='858ab5257facb593e7c6bbb3493df8b177fdd5b75c4e1fbee0394a5c4a5c6e1f'
CODE_SHA='7f33b5042fa59a09ae51cded80c2b4dcfbcaae50ca9ab79a1bd2240bfa2baa88'
OUTPUT_SHA='88364907b4e5aca1fe4f4fc61bed59c3d5f3001d32608bac8be85ebecc3825ec'
def digest(b): return hashlib.sha256(b).hexdigest()
def fs_sha(p): return digest(p.read_bytes())
def split(b):
    if len(b)<40 or b[:4]!=b'\0PBP': raise ValueError('invalid PBP')
    offsets=struct.unpack('<8I',b[8:40]); marks=offsets+(len(b),)
    if marks[0]!=40 or sorted(marks)!=list(marks): raise ValueError('invalid offsets')
    return b[:8],[b[i:j] for i,j in zip(marks,marks[1:])]
def pack(header,parts):
    offsets=[];cursor=40
    for s in parts: offsets.append(cursor);cursor+=len(s)
    return header+struct.pack('<8I',*offsets)+b''.join(parts)
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('base',type=Path);ap.add_argument('output',type=Path)
    ap.add_argument('--gamedata',required=True,type=Path,help='Extracted gamedata from your own authorized PC game')
    ap.add_argument('--gfxdata',required=True,type=Path,help='Extracted gfxdata from your own authorized PC game')
    a=ap.parse_args();base=a.base.resolve();out=a.output.resolve();gd=a.gamedata.resolve();gfx=a.gfxdata.resolve()
    if out.exists() or base==out or base in out.parents:ap.error('output must be new and outside base')
    for p in [base/'EBOOT.PBP',base/'runtime_data/episodes',base/'assets_converted',gd/'generic/gfxdata.xml',gfx/'gui/bubbles']:
        if not p.exists():ap.error(f'missing input: {p}')
    old=(base/'EBOOT.PBP').read_bytes();code=(ROOT/'binary/EBOOT.PBP').read_bytes()
    if digest(old)!=BASE_SHA:ap.error('base must be exact local v40 XMB EBOOT.PBP')
    if digest(code)!=CODE_SHA:ap.error('bad code PBP checksum')
    header,parts=split(old);_,new=split(code)
    if any(new[i] for i in (1,2,3,4,5,7)):ap.error('unexpected media in code package')
    parts[6]=new[6];merged=pack(header,parts)
    if digest(merged)!=OUTPUT_SHA:ap.error('repacked output differs from verified v46')
    expected=json.loads((ROOT/'tools/v46-private-output-sha256.json').read_text());out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.nfh-v46-',dir=out.parent) as tmp:
        work=Path(tmp);gen=work/'generate';gen.mkdir();private=work/'NFH';private.mkdir()
        subprocess.run([sys.executable,str(ROOT/'tools/generate_actions_v43.py'),'--gamedata',str(gd),'--gfxdata',str(gfx),'--runtime-data',str(base/'runtime_data')],cwd=gen,check=True)
        if fs_sha(gen/'action_assets_v41.h')!=fs_sha(ROOT/'source/action_assets_v41.h'):raise RuntimeError('source frame layout differs from verified release; incompatible local assets')
        subprocess.run([sys.executable,str(ROOT/'tools/make_fast_action_pages_v44.py')],cwd=gen,check=True)
        for path,sha in expected.items():
            if path=='EBOOT.PBP':continue
            f=gen/path
            if not f.is_file() or fs_sha(f)!=sha:raise RuntimeError('private generated file mismatch: '+path)
        for name in ('assets_converted','runtime_data','audio'):
            if (base/name).is_dir():shutil.copytree(base/name,private/name)
        (private/'EBOOT.PBP').write_bytes(merged)
        for path,sha in expected.items():
            if path=='EBOOT.PBP':continue
            f=private/path;f.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(gen/path,f)
        if any(fs_sha(private/p)!=sha for p,sha in expected.items()):raise RuntimeError('private output verification failed')
        private.rename(out)
    print(f'Private v46 assembled successfully: {out}; verified {len(expected)} changed files.')
    print('Copy privately to PSP/GAME only after backing up. Do not redistribute assembled output.')
if __name__=='__main__':main()
