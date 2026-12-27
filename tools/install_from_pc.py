#!/usr/bin/env python3
"""One-command offline fresh install from your own original PC game files.
The output contains YOUR protected game resources. Keep it private.
"""
import argparse,hashlib,json,subprocess,sys,tempfile
from pathlib import Path
HERE=Path(__file__).resolve().parent

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('source',type=Path,help='Your original game ISO or installed data folder');ap.add_argument('output',type=Path,help='New private game folder');ap.add_argument('--font-dir',type=Path,default=Path('/usr/share/fonts/noto'));ap.add_argument('--no-audio',action='store_true',help='Do not read or convert original audio');a=ap.parse_args();src=a.source.resolve();out=a.output.resolve()
 if out.exists() or src==out or (src.is_dir() and src in out.parents):ap.error('select an unused output directory outside source')
 out.parent.mkdir(parents=True,exist_ok=True)
 with tempfile.TemporaryDirectory(prefix='.nfh-private-build-',dir=out.parent) as d:
  job=Path(d)/'NFH';tools=HERE/'import-pc';run=lambda name,*args:subprocess.run([sys.executable,str(tools/name),*map(str,args)],check=True)
  run('prepare_pc_data.py',src,job);run('prepare_pc_ui.py',src,job,'--font-dir',a.font_dir)
  if not a.no_audio:run('prepare_pc_audio.py',src,job)
  r=json.loads((job/'IMPORT-REPORT.json').read_text());assert len(r['episodes'])==17
  if r['ui']['unmapped_actor_frames']:raise RuntimeError('original actor frames missing; no incomplete folder installed')
  for ep in r['episodes']:
   for n in ('scene.json','gameplay.json','visuals.json'):assert (job/'runtime_data/episodes'/ep['id']/n).is_file()
  if hashlib.sha256((job/'EBOOT.PBP').read_bytes()).hexdigest()!='fa499a22347c9eb6edf3ea3de3ccdc98f48a6e483e502f357414f6bab89912c9':raise RuntimeError('runtime executable SHA mismatch')
  r['audio']='omitted at user request' if a.no_audio else '20 exact converted original files (owner-local only)';r['limits']='Alternate regenerated menu/HUD, not v40 legacy pixel parity; physical PSP and every episode completion still require validation';(job/'IMPORT-REPORT.json').write_text(json.dumps(r,ensure_ascii=False,indent=2)+'\n')
  job.rename(out)
 print('Fresh private PSP folder created:',out);print('Copy locally to PSP/GAME/. Do not share the generated folder.')
if __name__=='__main__':main()
