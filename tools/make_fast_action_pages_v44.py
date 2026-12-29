#!/usr/bin/env python3
# Local user-provided atlas conversion: exactly the old glib2d RGBA4444
# pixel quantization and PSP's 16-byte by 8-row swizzle, zlib on disk.
import json,re,zlib,struct,hashlib,collections
from pathlib import Path
import numpy as np
from PIL import Image
root=Path('actions_v41');out=Path('actions_v44');out.mkdir(exist_ok=True)
a=json.load(open('actions-v41-audit.json'));f=[tuple(map(int,x.split(','))) for x in re.findall(r'\{(-?\d+(?:,-?\d+){6})\}',Path('action_assets_v41.h').read_text())]
bounds=collections.defaultdict(lambda:[0,0])
for p,x,y,w,h,*_ in f:
 if p>=0:bounds[p]=[max(bounds[p][0],x+w),max(bounds[p][1],y+h)]
def pow2(v,minimum):return max(minimum,1<<(v-1).bit_length())
def swizzle(raw,w,h):
 return raw.view(np.uint8).reshape(h,w*2).reshape(h//8,8,w*2//16,16).transpose(0,2,1,3).copy().tobytes()
manifest={};pixels=0
for p in range(a['pages']):
 im=np.asarray(Image.open(root/f'a{p:04}.png').convert('RGBA'))
 w,h=pow2(bounds[p][0],16),pow2(bounds[p][1],8)
 v=im[:h,:w].astype(np.uint16)>>4
 pix=(v[:,:,0]|v[:,:,1]<<4|v[:,:,2]<<8|v[:,:,3]<<12).astype('<u2')
 sw=swizzle(pix,w,h);comp=zlib.compress(sw,6)
 header=struct.pack('<4sHHII',b'P44A',w,h,len(comp),zlib.crc32(sw))
 dest=out/f'a{p:04}.p44';dest.write_bytes(header+comp)
 # Inverse tile layout and byte-for-byte compare with old GPU conversion.
 blob=dest.read_bytes();magic,pw,ph,n,crc=struct.unpack('<4sHHII',blob[:16]);raw=zlib.decompress(blob[16:]);assert magic==b'P44A' and pw==w and ph==h and n==len(comp) and zlib.crc32(raw)==crc
 restored=np.frombuffer(raw,dtype=np.uint8).reshape(h//8,w*2//16,8,16).transpose(0,2,1,3).copy().reshape(h,w*2).view('<u2').reshape(h,w)
 assert np.array_equal(pix,restored)
 for q,x,y,fw,fh,*_ in f:
  if q==p: assert x+fw<=w and y+fh<=h
 manifest[dest.name]={'w':w,'h':h,'bytes':len(blob),'raw_bytes':len(raw),'sha256':hashlib.sha256(blob).hexdigest()}
 pixels+=w*h
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('P44 verified',len(manifest),'pages',sum(x['bytes'] for x in manifest.values()),'compressed bytes',pixels*2,'raw bytes prior',len(manifest)*512*512*2)
