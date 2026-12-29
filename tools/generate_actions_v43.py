#!/usr/bin/env python3
# Build local action atlases exclusively from the user's existing original game files.
from pathlib import Path
import xml.etree.ElementTree as ET
import re, struct, json, argparse
import numpy as np
from PIL import Image
ap=argparse.ArgumentParser(description='Generate private local action atlases from extracted authorized files')
ap.add_argument('--gamedata',type=Path,required=True)
ap.add_argument('--gfxdata',type=Path,required=True)
ap.add_argument('--runtime-data',type=Path,required=True)
args=ap.parse_args();xml=args.gamedata.resolve();gfx=args.gfxdata.resolve();out=Path('actions_v41');out.mkdir(exist_ok=True)
index={x.relative_to(gfx).as_posix().lower():x for x in gfx.rglob('*.tga')}
def parse(p):
 data=p.read_bytes()
 try:s=data.decode('utf-8-sig')
 except UnicodeDecodeError:
  try:s=data.decode('utf-16') if data[:2] in (b'\xff\xfe',b'\xfe\xff') else data.decode('cp1252')
  except UnicodeDecodeError:s=data.decode('cp1252',errors='replace')
 return ET.fromstring('<root>'+re.sub(r'<\?xml.*?\?>','',s,flags=re.S)+'</root>')
def objs(p):
 r=parse(p)
 return r.findall('.//object')
def read_tga(f):
 b=f.read_bytes();idn,cm,typ=b[:3];w,h,dep,desc=struct.unpack_from('<HHBB',b,12)
 if cm or typ not in (2,10) or dep not in (16,24,32):return Image.open(f).convert('RGBA')
 n=w*h;k=dep//8;pos=18+idn
 if typ==2:raw=b[pos:pos+n*k]
 else:
  z=bytearray()
  while len(z)<n*k:
   a=b[pos];pos+=1;c=(a&127)+1
   if a&128:z.extend(b[pos:pos+k]*c);pos+=k
   else:z.extend(b[pos:pos+c*k]);pos+=c*k
  raw=z
 if k==2:
  v=np.frombuffer(raw,dtype='<u2').reshape(h,w)
  if desc&15==4: rgba=np.stack([((v>>8)&15)*17,((v>>4)&15)*17,(v&15)*17,((v>>12)&15)*17],axis=-1)
  else:rgba=np.stack([((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31,np.full_like(v,255)],axis=-1)
 else:
  v=np.frombuffer(raw,dtype=np.uint8).reshape(h,w,k);rgba=np.stack([v[:,:,2],v[:,:,1],v[:,:,0],v[:,:,3] if k==4 else np.full((h,w),255)],axis=-1)
 if not desc&32:rgba=rgba[::-1]
 if desc&16:rgba=rgba[:,::-1]
 return Image.fromarray(rgba.astype('uint8')).convert('RGBA')
frames=[]; clips=[]; files=[]; missing=[]
for epdir in [xml/'generic']+sorted(x for x in xml.iterdir() if x.is_dir() and re.match(r'(level_|tutorial_)',x.name)):
 ep=epdir.name
 g={o.get('name'):{f.get('image').lower():f.get('offset','0/0') for f in o.findall('.//file') if f.get('image')} for o in objs(epdir/'gfxdata.xml')}
 allowed=None
 if ep!='generic':
  j=json.load(open(args.runtime_data/'episodes'/ep/'gameplay.json'))
  allowed=set()
  for o in j['objects']+j['generic_objects']:
   oid=o.get('id',o.get('name'));og=o.get('gfx',oid)
   for a in o.get('actions',[]):
    if a.get('actor') not in ('woody','neighbor'):continue
    if a.get('actoranim') not in (None,'inv'):allowed.add((a['actor'],a['actoranim']))
    if a.get('objanim') not in (None,'inv','ms'):allowed.add((oid,a['objanim']));allowed.add((og,a['objanim']))
 for ob in objs(epdir/'anims.xml'):
  oid=ob.get('name')
  if ep=='generic' and oid not in ('neighbor','woody','dog','chili'):continue
  for anim in ob.findall('animation'):
   name=anim.get('name')
   if ep!='generic' and allowed is not None and (oid,name) not in allowed:continue
   if ep=='generic' and oid in ('dog','chili') and name not in ('sleep','wakeup','bark1','bark3','fallasleep'):continue
   if ep=='generic' and oid in ('neighbor','woody') and (name.startswith(('mg','ms','sn')) or name in ('idle1','idle2')):continue
   seq=[];unique={}
   for f in anim.findall('frame'):
    n=f.get('gfx')
    if not n:seq.append(None);continue
    n=n.lower();ref=index.get((oid+'/'+n).lower());offset=g.get(oid,{}).get(n)
    if not ref or offset is None:missing.append((ep,oid,name,n));seq.append(None);continue
    if n not in unique:unique[n]=(ref,tuple(map(int,offset.split('/'))))
    seq.append(n)
   if not unique:continue
   packs=[];page=Image.new('RGBA',(512,512));x=y=row=0;mapping={};pageidx=len(files);path='a%04d.png'%pageidx
   def flush():
    global pageidx,path,page,x,y,row
    if x or y:
     page.save(out/path,compress_level=3);files.append(path)
    pageidx=len(files);path='a%04d.png'%pageidx;page=Image.new('RGBA',(512,512));x=y=row=0
   for n,(p,off) in unique.items():
    im=read_tga(p);im=im.resize(((im.width+1)//2,(im.height+1)//2),Image.Resampling.LANCZOS)
    w,h=im.size
    if w>512 or h>512:missing.append((ep,oid,name,n,'oversize'));continue
    if x+w>512:x=0;y+=row;row=0
    if y+h>512:flush()
    page.alpha_composite(im,(x,y));mapping[n]=(pageidx,x,y,w,h,*off)
    x+=w;row=max(row,h)
   flush()
   if not mapping:continue
   start=len(frames)
   for n in seq:frames.append(mapping.get(n,(-1,0,0,0,0,0,0)))
   clips.append((ep,oid,name,start,len(seq),int(anim.get('type')=='loop')))
# Original intent bubbles (generic icons) from local game graphics. Separate small sheet.
icons=[];im=Image.new('RGBA',(512,512));x=y=row=0
for p in sorted((gfx/'gui/bubbles').glob('*.tga')):
 a=read_tga(p);a.thumbnail((46,46),Image.Resampling.LANCZOS)
 w,h=a.size
 if x+w>512:x=0;y+=row;row=0
 if y+h>512:break
 im.alpha_composite(a,(x,y));icons.append((p.stem.lower().removeprefix('bubble_'),x,y,w,h));x+=w;row=max(row,h)
im.save(out/'intent.png',compress_level=3)
with open('action_assets_v41.h','w') as f:
 f.write('/* Local original game XML action atlas index; generated, not a music resource. */\n')
 f.write('typedef struct {short page,x,y,w,h,ox,oy;} NfhActionFrame;\nstatic const NfhActionFrame action_frames_v41[]={\n')
 f.write(',\n'.join('{'+','.join(map(str,v))+'}' for v in frames)+'};\n')
 f.write('typedef struct { const char *episode,*object,*name; unsigned start,n; int loop;} NfhActionClip;\nstatic const NfhActionClip action_clips_v41[]={\n')
 f.write(',\n'.join('{'+','.join([json.dumps(v) for v in a[:3]]+list(map(str,a[3:])))+'}' for a in clips)+'};\n')
 f.write('typedef struct {const char *name;short x,y,w,h;} NfhIntentArt;\nstatic const NfhIntentArt action_intents_v41[]={\n')
 f.write(',\n'.join('{'+json.dumps(a[0])+','+','.join(map(str,a[1:]))+'}' for a in icons)+'};\n')
print('clips',len(clips),'frames',len(frames),'pages',len(files),'intent icons',len(icons),'missing refs',len(missing))
Path('actions-v41-audit.json').write_text(json.dumps({'clips':clips,'missing':missing,'pages':len(files),'icons':icons},indent=2))
