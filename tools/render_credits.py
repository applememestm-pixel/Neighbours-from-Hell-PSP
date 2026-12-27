import argparse
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
import json,hashlib
ap=argparse.ArgumentParser(description='Update locally prepared credit and warning images')
ap.add_argument('base',type=Path);ap.add_argument('output',type=Path);ap.add_argument('--font-dir',type=Path,required=True);args=ap.parse_args()
base=args.base;delta=args.output;fontdir=args.font_dir
def font(size,bold=False):
 return ImageFont.truetype(str(fontdir/('NotoSans-Bold.ttf' if bold else 'NotoSans-Regular.ttf')),size)
def center(draw,y,text,size,color,bold=False,cx=241):
 f=font(size,bold)
 b=draw.textbbox((0,0),text,font=f,anchor='lt')
 if b[2]-b[0]>350:raise ValueError((text,b))
 draw.text((cx,y),text,font=f,fill=color,anchor='mt')
files=[]
for lang,p in [('ru','assets_converted/parity/credits.png'),('en','assets_converted/parity/en/credits.png')]:
 old=base/p
 im=Image.open(old).convert('RGBA');d=ImageDraw.Draw(im)
 # Original cinema scene preserved. Restore only the interior paper area that
 # contained old captions; white surface and characters outside remain untouched.
 d.rectangle((59,39,420,100),fill=(255,255,255,255))
 d.rectangle((59,182,190,196),fill=(255,255,255,255))
 green=(22,82,60); black=(30,34,34); muted=(78,84,82)
 center(d,43,'АВТОР ПОРТА PSP' if lang=='ru' else 'PSP PORT BY',12,muted,True)
 center(d,62,'VPST from CeZeOs™',24,green,True)
 # The rule creates visual roles, not a decorative card that competes with title.
 d.line((105,95,377,95),fill=(211,220,215),width=1)
 center(d,103,'Оригинальная игра: JoWooD Productions' if lang=='ru' else 'Original game: JoWooD Productions',14,black)
 center(d,125,'Основа PSP-порта: dntrnk (MIT)' if lang=='ru' else 'Fan-port base: dntrnk (MIT)',14,black)
 center(d,145,'Права на игру: THQ Nordic' if lang=='ru' else 'Game rights: THQ Nordic',12,muted)
 center(d,164,'t.me/pspdevlogdntrnk',10,muted)
 center(d,184,'X / O — вернуться в меню' if lang=='ru' else 'X / O — back to menu',12,black)
 dest=delta/p;dest.parent.mkdir(parents=True,exist_ok=True);im.save(dest,optimize=True)
 files.append((p,old,dest))
for lang in ['ru','en']:
 p=f'assets_converted/studio/warning_{lang}.png';old=base/p
 im=Image.open(old).convert('RGBA');d=ImageDraw.Draw(im)
 d.rectangle((0,211,479,240),fill=(0,0,0,255))
 credit='Порт: VPST from CeZeOs™  •  Основа: dntrnk (MIT)' if lang=='ru' else 'Ported by VPST from CeZeOs™  •  Base: dntrnk (MIT)'
 f=font(13)
 assert d.textbbox((0,0),credit,font=f)[2]<444
 d.text((240,217),credit,font=f,fill=(222,222,222),anchor='mt')
 dest=delta/p;dest.parent.mkdir(parents=True,exist_ok=True);im.save(dest,optimize=True)
 files.append((p,old,dest))
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest={'files':[{'path':p,'old_sha256':sha(o),'new_sha256':sha(n),'bytes':n.stat().st_size} for p,o,n in files],'required_eboot_sha256':'71bdc4d8b697e8b10c63d4db067366cef3c79c3f74c031b75c17800b901471c6'}
(args.output/'credit-audit.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))
