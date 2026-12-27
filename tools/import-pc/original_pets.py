import sys
from prepare_pc_data import read_tga
import struct
from pathlib import Path
import xml.etree.ElementTree as E,re
from PIL import Image
p=Path('assets_converted/parity');src=Path(sys.argv[1])

a=E.parse(src/'gamedata/generic/anims.xml').getroot();g=E.fromstring('<all>'+re.sub(r'<\?xml[^>]*>','',(src/'gamedata/generic/gfxdata.xml').read_text(encoding='cp1252'))+'</all>')
def obj(name):return next(n for n in a.iter('object') if n.get('name')==name)
header=[]
for name in ['doorleft','doorright','doorback']:
 o=obj(name);r=o.find('region');x,y=map(int,r.get('position').split('/'));w,h=map(int,r.get('size').split('/'))
 frame=next(n for n in o.iter('animation') if n.get('name')=='ms').find('frame').get('gfx')
 read_tga(next(x for x in (src/'gfxdata'/name).iterdir() if x.name.lower()==frame.lower())).save(p/f'room_{name}.png')
 header.append((x,y,w,h))
s='static const short source_door_rects[3][4]={'+','.join('{'+','.join(map(str,x))+'}' for x in header)+'};\n'
for pet,hx,hy in [('chili',475,405),('dog',473,435)]:
 o=obj(pet);r=next(n for n in g.iter() if n.tag=='object' and n.get('name')==pet) if False else None
 for phase in ['sleep','bark1']:
  seq=next(n for n in o.iter('animation') if n.get('name')==phase)
  frames=[]
  for i,fr in enumerate(seq.findall('frame')):
   fname=fr.get('gfx');path=next((x for x in (src/'gfxdata'/pet).iterdir() if x.name.lower()==fname.lower()),None)
   if path is None:continue
   m=next((node for node in g.iter('file') if (node.get('image') or '').lower()==fname.lower()),None)
   if m is None:continue
   x,y=map(int,m.get('offset').split('/'));im=read_tga(path);frames.append((im,x-hx,y-hy))
  if not frames:raise ValueError((pet,phase))
  # common pivot region across native frames, packed atlas with <=512px rows
  minx=min(x for _,x,y in frames);miny=min(y for _,x,y in frames);maxx=max(x+im.width for im,x,y in frames);maxy=max(y+im.height for im,x,y in frames)
  w=maxx-minx;h=maxy-miny;tw=(w+1)//2;th=(h+1)//2;col=max(1,512//tw);rows=(len(frames)+col-1)//col
  at=Image.new('RGBA',(col*tw,rows*th))
  for i,(im,x,y) in enumerate(frames):
   frame=Image.new('RGBA',(w,h));frame.alpha_composite(im,(x-minx,y-miny));at.alpha_composite(frame.resize((tw,th),Image.Resampling.LANCZOS),(i%col*tw,i//col*th))
  assert at.width<=512 and at.height<=512
  at.save(p/f'{pet}_{phase}.png');s+=f'static const short {pet}_{phase}[]={{'+','.join(map(str,(minx,miny,w,h,col,len(frames),tw,th)))+'};\n'
Path('house_anim_v24.h').write_text(s)
