import sys
from prepare_pc_data import read_tga
from pathlib import Path
from PIL import Image
import struct,re,xml.etree.ElementTree as E,math
src=Path(sys.argv[1]);
a=E.parse(src/'gamedata/generic/anims.xml').getroot();w=next(n for n in a.iter('object') if n.get('name')=='woody')
g=E.fromstring('<all>'+re.sub(r'<\?xml[^>]*>','',(src/'gamedata/generic/gfxdata.xml').read_text(encoding='cp1252'))+'</all>');o=next(n for n in g.findall('object') if n.get('name')=='woody')
offset={f.get('image').lower():tuple(map(int,f.get('offset').split('/'))) for f in o.iter('file')}
files={f.name.lower():f for f in (src/'gfxdata/woody').iterdir()}
frames=[]
for phase in ['sn1','sn3']:
 for f in next(x for x in w.findall('animation') if x.get('name')==phase).findall('frame'):
  name=f.get('gfx').lower();im=read_tga(files[name]);im=im.resize(((im.width+1)//2,(im.height+1)//2),Image.Resampling.LANCZOS);frames.append((im,offset[name]))
cw=max(im.width for im,_ in frames);ch=max(im.height for im,_ in frames);cols=512//cw;rows=math.ceil(len(frames)/cols);assert rows*ch<=512
atlas=Image.new('RGBA',(cols*cw,rows*ch));rects=[]
for i,(im,(x,y)) in enumerate(frames):
 sx=i%cols*cw;sy=i//cols*ch;atlas.alpha_composite(im,(sx,sy));rects.append((sx,sy,im.width,im.height,x-464,y-418))
atlas.save('assets_converted/parity/woody_sneak.png',optimize=True)
Path('sneak_anim_v31.h').write_text('static const short woody_sneak_frames[22][6]={'+','.join('{'+','.join(map(str,x))+'}' for x in rects)+'};\n')
print('Original sn1/sn3',len(frames),atlas.size)
