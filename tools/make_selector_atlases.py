import argparse
from pathlib import Path
from PIL import Image
import numpy as np
import json,hashlib
ap=argparse.ArgumentParser(description='Build selector art from compatible local prepared assets')
ap.add_argument('base',type=Path);ap.add_argument('output',type=Path);args=ap.parse_args()
root=args.base/'assets_converted/parity'
out=args.output/'assets_converted/parity'
rows=[]
def put_padded(atlas,img,x,y):
 a=np.asarray(img.convert('RGBA'))
 a=np.pad(a,((1,1),(1,1),(0,0)),mode='edge')
 atlas.paste(Image.fromarray(a), (x,y))
for lang in ['', 'en']:
 dest=out/lang;dest.mkdir(parents=True,exist_ok=True)
 src=root/lang
 cards=[Image.open(src/f'detail_{i}.png').convert('RGBA') for i in range(17)]
 briefs=[Image.open(src/f'brief_{i}.png').convert('RGBA') for i in range(17)]
 for pack,start in enumerate([0,12]):
  n=min(12,17-start)
  a=Image.new('RGBA',(156*min(3,n),110*((n+2)//3)))
  for ep in range(start,start+n):
   i=ep-start;x,y=i%3*156,i//3*110
   put_padded(a,cards[ep].crop((13,29,167,128)),x,y)
   put_padded(a,cards[ep].crop((60,242,79,248)),x,y+101)
   # Prove lossless reconstruction, including the rest of the unchanged background.
   rec=cards[0].copy()
   rec.paste(a.crop((x+1,y+1,x+155,y+100)),(13,29))
   rec.paste(a.crop((x+1,y+102,x+20,y+108)),(60,242))
   assert np.array_equal(np.asarray(rec),np.asarray(cards[ep])),(lang,ep)
  a.save(dest/f'selector_cards_{pack}.png',optimize=True)
 for pack,start in enumerate([0,9]):
  n=min(9,17-start)
  a=Image.new('RGBA',(159*min(3,n),142*((n+2)//3)))
  for ep in range(start,start+n):
   i=ep-start;x,y=i%3*159,i//3*142
   b=briefs[ep];put_padded(a,b,x,y)
   assert np.array_equal(np.asarray(a.crop((x+1,y+1,x+158,y+1+b.height))),np.asarray(b)),(lang,ep)
  colors=len(set(a.get_flattened_data()))
  assert colors<=256,(lang,pack,colors)
  a.save(dest/f'selector_briefs_{pack}.png',optimize=True)
  rows.append({'language':lang or 'ru','brief_pack':pack,'RGBA_unique':colors,'size':a.size})
(args.output/'atlas-audit.json').write_text(json.dumps(rows,indent=2)+'\n')
print('All 34 detail backgrounds and 34 briefings exactly recover from crop atlases',rows)
