import sys
from prepare_pc_data import read_tga
from pathlib import Path
from PIL import Image
import xml.etree.ElementTree as E,re,math,struct
src=Path(sys.argv[1]);out=Path('assets_converted/parity')

an=E.parse(src/'gamedata/generic/anims.xml').getroot()
gfx=E.fromstring('<all>'+re.sub(r'<\?xml[^>]*>','',(src/'gamedata/generic/gfxdata.xml').read_text(encoding='cp1252'))+'</all>')
head=['/* Source: local original generic/anims.xml and gfxdata.xml. */','typedef struct { short sx,sy,w,h,ox,oy; } DoorFrame;','typedef struct {const char*name;const DoorFrame*frames;const unsigned char*enter,*leave;const signed char*enter_sfx,*leave_sfx;int enter_n,leave_n;} DoorPack;']
packs=[];manifest=[]
for kind,name in enumerate(['doorleft','doorright','doorback']):
 a=next(n for n in an.iter('object') if n.get('name')==name)
 g=next(n for n in gfx.findall('object') if n.get('name')==name)
 offset={f.get('image').lower():tuple(map(int,f.get('offset').split('/'))) for f in g.iter('file')}
 source={f.name.lower():f for f in (src/'gfxdata'/name).iterdir()}
 for actor in ['woody','neighbor']:
  seqs=[next(x for x in a.findall('animation') if x.get('name')==actor+'_'+phase) for phase in ['enter','leave']]
  sequence=[[f.get('gfx').lower() for f in x.findall('frame')] for x in seqs]
  unique=list(dict.fromkeys(sum(sequence,[])))
  imgs=[]
  for f in unique:
   im=read_tga(source[f]);im=im.resize(((im.width+1)//2,(im.height+1)//2),Image.Resampling.LANCZOS);imgs.append(im)
  w=max(i.width for i in imgs);h=max(i.height for i in imgs);cols=512//w;rows=math.ceil(len(imgs)/cols);assert rows*h<=512,(name,actor,w,h,cols,rows)
  atlas=Image.new('RGBA',(cols*w,rows*h));frames=[]
  for i,(f,im) in enumerate(zip(unique,imgs)):
   x,y=i%cols*w,i//cols*h;atlas.alpha_composite(im,(x,y));ox,oy=offset[f];frames.append((x,y,im.width,im.height,ox,oy))
  key=f'door_{kind}_{actor}';fname=key+'.png';atlas.save(out/fname,optimize=True)
  head.append('static const DoorFrame '+key+'_frames[]={'+','.join('{'+','.join(map(str,x))+'}' for x in frames)+'};')
  for phase,seq,xml in zip(['enter','leave'],sequence,seqs):
   head.append('static const unsigned char '+key+'_'+phase+'[]={'+','.join(str(unique.index(f)) for f in seq)+'};')
   snd=[1 if 'door_open' in (f.get('sfx') or '') else 6 if 'door_close' in (f.get('sfx') or '') else -1 for f in xml.findall('frame')]
   head.append('static const signed char '+key+'_'+phase+'_sfx[]={'+','.join(map(str,snd))+'};')
  packs.append('{"'+fname+'",'+key+'_frames,'+key+'_enter,'+key+'_leave,'+key+'_enter_sfx,'+key+'_leave_sfx,'+str(len(sequence[0]))+','+str(len(sequence[1]))+'}')
  manifest.append((name,actor,len(sequence[0]),len(sequence[1]),len(unique),atlas.size))
head.append('static const DoorPack door_packs[6]={'+','.join(packs)+'};')
Path('door_anim_v31.h').write_text('\n'.join(head)+'\n')
print(manifest)
