#!/usr/bin/env python3
"""Optional LOCAL-only conversion of the owner's supplied original audio bundle.
Reads exact original music/effects from own sfxdata.bnd and decodes to the PSP
runtime PCM format. No downloads, no synthesized music, no fallback/reconstruction.
"""
from __future__ import annotations
import argparse,hashlib,json,shutil,subprocess,tempfile,zipfile
from pathlib import Path,PurePosixPath
MUSIC=('titel','ingame1_normal','ingame2_normal','ingame1_fast','ingame2_fast','ingame1_slow','ingame2_slow','jingle_caught','jingle_failed','jingle_joke','jingle_levelstart','jingle_success_normal','jingle_success_perfect')
EFFECTS=('but1','door_open1','give_take1','install1','illegal','but_hover1','door_close1')

def input_audio(src,temp):
 if src.is_file() and src.suffix.lower()=='.iso':
  exe=shutil.which('7z') or shutil.which('7zz');assert exe,'7-Zip required'
  raw=subprocess.check_output([exe,'l','-slt',str(src)],text=True,errors='replace')
  # Explicitly select the ordinary low-memory original bundle (not high bitrate alternate).
  z=[p[7:] for p in raw.splitlines() if p.startswith('Path = ') and PurePosixPath(p[7:].replace('\\','/')).name.casefold()=='sfxdata.bnd']
  if len(z)!=1:raise ValueError('ordinary original sfxdata.bnd not found uniquely')
  p=temp/'sfxdata.bnd'
  with p.open('xb') as f:subprocess.run([exe,'x','-so',str(src),z[0]],stdout=f,check=True)
  return p
 if src.is_file() and src.name.casefold()=='sfxdata.bnd':return src
 if src.is_dir():
  z=[p for p in src.rglob('*') if p.is_file() and p.name.casefold()=='sfxdata.bnd' and not p.is_symlink()]
  if len(z)==1:return z[0]
 raise ValueError('supply your own original PC disc, original game data folder, or exact sfxdata.bnd')

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('source',type=Path);ap.add_argument('prepared_data',type=Path);a=ap.parse_args();out=a.prepared_data.resolve();src=a.source.resolve()
 if not (out/'EBOOT.PBP').is_file() or not (out/'IMPORT-REPORT.json').is_file():ap.error('fresh imported PSP folder required')
 if (out/'audio').exists():ap.error('audio output already exists; will not overwrite')
 ffmpeg=shutil.which('ffmpeg');assert ffmpeg,'ffmpeg required'
 with tempfile.TemporaryDirectory(prefix='.nfh-audio-local-',dir=out.parent) as td:
  tmp=Path(td);b=input_audio(src,tmp);total=0;report=[];dest=tmp/'audio';dest.mkdir();requests={**{f'music/{n}.mp3':n+'.pcm' for n in MUSIC},**{f'sfx/{n}.wav':'sfx_'+n+'.pcm' for n in EFFECTS}}
  with zipfile.ZipFile(b) as z:
   members={}
   for m in z.infolist():
    key=m.filename.replace('\\','/').casefold()
    if key in requests:
     if key in members:raise ValueError(f'duplicate original entry: {key}')
     if m.file_size>32*1024*1024:raise ValueError(f'oversized original entry: {key}')
     members[key]=m
   missing=set(requests)-members.keys()
   if missing:raise ValueError(f'original audio unavailable: {sorted(missing)}; refusing to invent replacements')
   for key,name in requests.items():
    p=tmp/PurePosixPath(key).name;original=z.read(members[key]);p.write_bytes(original);dst=dest/name
    subprocess.run([ffmpeg,'-hide_banner','-loglevel','error','-nostdin','-i',str(p),'-vn','-ac','1','-ar','22050','-c:a','pcm_s16le','-f','s16le',str(dst)],check=True)
    size=dst.stat().st_size
    if size==0 or size%2:raise ValueError(f'invalid PCM: {name}')
    if name.startswith('sfx_'):total+=size//2
    report.append({'name':name,'source_member':key,'source_sha256':hashlib.sha256(original).hexdigest(),'pcm_sha256':hashlib.sha256(dst.read_bytes()).hexdigest(),'bytes':size})
    p.unlink()
  if total>112000:raise ValueError('sound effects exceed verified runtime pool, no clipping made')
  (dest/'LOCAL-PROVENANCE.json').write_text(json.dumps({'source_bundle_sha256':hashlib.sha256(b.read_bytes()).hexdigest(),'format':'mono s16le 22050 Hz','effect_samples':total,'files':report,'license_scope':'owner-provided local game audio; do not distribute'},indent=2)+'\n')
  dest.rename(out/'audio')
 print('Converted',len(report),'exact owner-local tracks/effects; pool',total,'samples. Keep output private.')
if __name__=='__main__':main()
