#!/usr/bin/env python3
"""Offline importer from the owner's own PC disc or original BND archives.
Builds v40 scene/gameplay and renderable house/object assets. No music,
executables, downloaded resources, or legacy PSP assets are accepted.
"""
from __future__ import annotations
import argparse, hashlib, json, os, re, shutil, stat, struct, subprocess, sys, tempfile, zipfile
from pathlib import Path, PurePosixPath
import xml.etree.ElementTree as ET
import numpy as np
from PIL import Image
from scene_gameplay_import import import_scene, generic_doc, normalize_object, walk, validate
from pc_xml_import import parse_xml
from pack_runtime_data import strip_sound_refs

BUNDLES=('gamedata.bnd','gfxdata.bnd')
LIMIT=512*1024*1024

def digest(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def safe_extract(archive, out, ext):
    # Both original BND files are ZIP containers. Only XML/TGA go through.
    with zipfile.ZipFile(archive) as z:
        seen=set();size=0; rows=[]
        for inf in z.infolist():
            n=inf.filename.replace('\\','/');p=PurePosixPath(n)
            if p.is_absolute() or not p.parts or '..' in p.parts or ':' in p.parts[0] or '\x00' in n: raise ValueError(f'unsafe archive path: {n!r}')
            if inf.is_dir():continue
            if stat.S_ISLNK((inf.external_attr>>16)&0xffff):raise ValueError('symlink is not supported')
            if p.suffix.lower()!=ext or p.name.lower()=='sfxdata.xml':continue
            key=p.as_posix().casefold()
            if key in seen:raise ValueError('ambiguous duplicate in bundle')
            seen.add(key);size+=inf.file_size
            if size>LIMIT:raise ValueError('extracted payload exceeds size limit')
            rows.append((p,inf))
        for p,inf in rows:
            target=out.joinpath(*p.parts);target.parent.mkdir(parents=True,exist_ok=True)
            with z.open(inf) as src,target.open('xb') as dst:shutil.copyfileobj(src,dst)
    return len(rows)

def input_bundles(source,temp):
    if source.is_file() and source.suffix.lower()=='.iso':
        exe=shutil.which('7z') or shutil.which('7zz')
        if not exe:raise ValueError('7-Zip CLI is required for ISO input; alternatively point to your installed data directory')
        raw=subprocess.check_output([exe,'l','-slt',str(source)],text=True,errors='replace')
        paths=[x[7:] for x in raw.splitlines() if x.startswith('Path = ')]
        ret={}
        for name in BUNDLES:
            entries=[x for x in paths if PurePosixPath(x.replace('\\','/')).name.casefold()==name]
            if len(entries)!=1:raise ValueError(f'expected exactly one {name} on disc')
            p=temp/name
            with p.open('xb') as f:subprocess.run([exe,'x','-so',str(source),entries[0]],stdout=f,check=True)
            if not p.stat().st_size or p.stat().st_size>LIMIT:raise ValueError('invalid bundle size')
            ret[name]=p
        return ret
    if source.is_dir():
        ret={}
        for name in BUNDLES:
            entries=[p for p in source.rglob('*') if p.is_file() and p.name.casefold()==name and not p.is_symlink()]
            if len(entries)!=1:raise ValueError(f'expected exactly one {name} in original data directory')
            ret[name]=entries[0]
        return ret
    raise ValueError('provide an original PC ISO or directory containing the two original data bundles')

def read_tga(path):
    raw=path.read_bytes()
    if len(raw)<18:raise ValueError('truncated TGA')
    id_len,cmap,typ=raw[:3];w,h,bpp,desc=struct.unpack_from('<HHBB',raw,12)
    if not 0<w<=4096 or not 0<h<=4096:raise ValueError('invalid texture bounds')
    if cmap or typ not in (2,10) or bpp not in (16,24,32):
        with Image.open(path) as im:return im.convert('RGBA')
    n=w*h;step=bpp//8;pos=18+id_len
    if typ==2:
        if pos+n*step>len(raw):raise ValueError('truncated raw TGA')
        a=np.frombuffer(raw[pos:pos+n*step],dtype=np.uint8).reshape(n,step)
    else:
        a=np.empty((n,step),dtype=np.uint8);i=0
        while i<n:
            if pos>=len(raw):raise ValueError('truncated TGA RLE')
            head=raw[pos];pos+=1;count=(head&127)+1;size=step if head&128 else step*count
            if i+count>n or pos+size>len(raw):raise ValueError('invalid TGA RLE')
            packet=np.frombuffer(raw[pos:pos+size],dtype=np.uint8).reshape(-1,step)
            a[i:i+count]=packet;pos+=size;i+=count
    rgba=np.empty((n,4),dtype=np.uint8)
    if bpp==16:
        p=a[:,0].astype(np.uint16)|(a[:,1].astype(np.uint16)<<8);ab=desc&15
        if ab==0:
            rgba[:,0]=((p>>11)&31)*255//31;rgba[:,1]=((p>>5)&63)*255//63;rgba[:,2]=(p&31)*255//31;rgba[:,3]=255
        elif ab==4:
            rgba[:,0]=((p>>8)&15)*17;rgba[:,1]=((p>>4)&15)*17;rgba[:,2]=(p&15)*17;rgba[:,3]=((p>>12)&15)*17
        else:raise ValueError(f'unsupported 16-bit alpha {ab}')
    else:
        rgba[:,:3]=a[:,[2,1,0]];rgba[:,3]=a[:,3] if bpp==32 else 255
    rgba=rgba.reshape(h,w,4)
    if not desc&0x20:rgba=rgba[::-1]
    if desc&0x10:rgba=rgba[:,::-1]
    return Image.fromarray(np.ascontiguousarray(rgba))

def save(im,path):path.parent.mkdir(parents=True,exist_ok=True);im.save(path,optimize=True)
def write(path,obj):path.parent.mkdir(parents=True,exist_ok=True);path.write_text(json.dumps(obj,ensure_ascii=False,separators=(',',':'))+'\n',encoding='utf-8')
def xml_obj(path):return {o.get('name'):o for o in parse_xml(path)[0].findall('object')}
def frame_ref(gfx,anims,name,phase=None):
    o=gfx.get(name)
    if o is None:return None
    files={f.get('image','').casefold():f for f in o.findall('.//file')}
    if not files:return None
    anim=anims.get(name);ch=None
    if anim is not None:
        for choice in ([phase] if phase else [])+['ms','ms0','idle']:
            z=next((v for v in anim.findall('animation') if v.get('name')==choice),None)
            if z is not None:
                # Empty first frame means intentionally invisible idle, not fake sprite.
                f=z.find('frame')
                if f is not None:
                    key=f.get('gfx','').casefold();ch=files.get(key)
                    if not key:return None
                    if ch is not None:break
    if ch is None:ch=next(iter(files.values()))
    return ch

def xy(value):return tuple(map(int,(value or '0/0').split('/')))
def source_tga(index,name,entry):
    key=(name+'/'+entry.get('image')).replace('\\','/').casefold()
    p=index.get(key)
    if p is None:raise ValueError(f'original TGA missing: {key}')
    return p

def scene_data(raw,ep_dir,gen,quotas):
    write(ep_dir/'scene.json',strip_sound_refs(raw)); game=import_scene(ep_dir/'scene.json',gen)
    errs,warns=validate(game)
    if errs:raise ValueError(f'{raw["id"]}: {errs}')
    info=quotas[raw['id']];game['min_quota']=int(info['minquota']);game['time_source_ticks']=int(info['time'])
    doors={d['name']:d.get('position_pc',[0,0]) for r in game['rooms'] for d in r['doors']}
    for obj in game['objects']+game['generic_objects']:
        if obj['id'] in doors:
            dx,dy=doors[obj['id']]
            for h in obj['hotspots']:
                x,y=h.setdefault('offset_in_door_pc',h['offset_pc']);h['offset_pc']=[x+dx,y+dy]
    write(ep_dir/'gameplay.json',game);return game,warns

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('source',type=Path);ap.add_argument('output',type=Path);a=ap.parse_args();src=a.source.resolve();out=a.output.resolve()
    if out.exists() or src==out or (src.is_dir() and src in out.parents):ap.error('output must be an unused directory outside source')
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.nfh-import-',dir=out.parent) as td:
        tmp=Path(td); b=input_bundles(src,tmp);g=tmp/'gamedata';x=tmp/'gfxdata'; gc=safe_extract(b['gamedata.bnd'],g,'.xml');xc=safe_extract(b['gfxdata.bnd'],x,'.tga');print('Extracted XML',gc,'TGA',xc,flush=True)
        ir=tmp/'season.json';subprocess.run([sys.executable,str(Path(__file__).parent/'pc_xml_import.py'),str(g),str(ir)],check=True)
        season=json.loads(ir.read_text());work=tmp/'NFH';work.mkdir();runtime=work/'runtime_data/episodes';assets=work/'assets_converted';assets.mkdir();runtime.mkdir(parents=True)
        index={p.relative_to(x).as_posix().casefold():p for p in x.rglob('*.tga')}; index.update({p.relative_to(x).as_posix().casefold():p for p in x.rglob('*.TGA')})
        gen=[o for n in walk(generic_doc(g/'generic/objects.xml')) if n.get('tag') in ('object','actor','door') if (o:=normalize_object(n))]
        quota={n.get('name'):n.attrib for n in ET.parse(g/'leveldata.xml').iter('level')}; gg=xml_obj(g/'generic/gfxdata.xml');ga=xml_obj(g/'generic/anims.xml')
        report={'version':1,'original_bnd_sha256':{k:digest(v) for k,v in b.items()},'xml_files':gc,'tga_files':xc,'episodes':[],'limits':'UI and specialized actor atlases not yet prepared; output is data-only intermediate, not playable'}
        # Real original generic walk sprites are emitted from XML. Current v40 requires special atlases too.
        actors={}
        for who in ['woody','neighbor']:
            files={f.get('image').casefold():f for f in gg[who].iter('file')}
            seq=next(z for z in ga[who].findall('animation') if z.get('name')=='mg1');rows=[]
            for i,f in enumerate(seq.findall('frame')):
                ref=files.get(f.get('gfx','').casefold())
                if ref is None:continue
                im=read_tga(source_tga(index,who,ref));im=im.resize(((im.width+1)//2,(im.height+1)//2),Image.Resampling.LANCZOS)
                rel=f'assets_converted/common/{who}_walk_{i:02d}.png';save(im,work/rel);rows.append({'file':rel,'x':0,'y':0,'w':im.width,'h':im.height})
            actors[who]=rows
        for raw in season['episodes']:
            eid=raw['id']; ep=runtime/eid;game,warns=scene_data(raw,ep,gen,quota);sg=xml_obj(g/eid/'gfxdata.xml');sa=xml_obj(g/eid/'anims.xml');scene=raw['files']['level.xml']['scene_layout']
            ref=frame_ref(sg,sa,'house');source=read_tga(source_tga(index,'house',ref)); tiles=[]
            for y in range(0,source.height,512):
                for xx in range(0,source.width,512):
                    tile=source.crop((xx,y,min(xx+512,source.width),min(y+512,source.height)));w,h=tile.size;tile=tile.resize(((w+1)//2,(h+1)//2),Image.Resampling.LANCZOS); rel=f'assets_converted/{eid}/house/house-runtime-{len(tiles):02d}.png'; save(tile,work/rel);tiles.append({'file':rel,'x':xx,'y':y,'w':w,'h':h})
            names=list(dict.fromkeys(game['room_object_ids']+[r['target'] for r in game['combinations'] if r.get('target') and '/' in r['target']]))
            defs={o['id']:o for o in game['objects']+game['generic_objects']}; objects=[];missing=[]
            # Dummy door instances are geometry/proxy objects, not separate visible art.
            names=[n for n in names if not n.endswith('_dummy')]
            # Earlier tested runtime explicitly imported these critical transformed stills.
            special={'level_barbecue':{'bal/barbecue_burn':('bal/barbecue_burn','ms'),'bal/plant_dead':('bal/plant_dead','ms')},'level_pig':{'bed/bed_sleep':('bed/bed','sleep'),'bed/teeth':('bed/teeth','ms')},'level_laundry':{'bal/clothes':('bal/clothes','ms'),'bed/ironingboard_clothes':('bed/ironingboard_clothes','ms')}}.get(eid,{})
            names=list(dict.fromkeys(names+list(special)))
            if eid in ('tutorial_2','tutorial_3') and 'anc/ark' not in names:names.append('anc/ark')
            for name in names:
                gfx,phase=special.get(name,(defs.get(name,{}).get('gfx') or name,None));ref=frame_ref(sg,sa,gfx,phase)
                if ref is None:ref=frame_ref(gg,ga,gfx,phase)
                if ref is None and name=='anc/ark' and eid in ('tutorial_2','tutorial_3'):
                    gfx='anc/ark';ref=frame_ref(xml_obj(g/'level_peep/gfxdata.xml'),xml_obj(g/'level_peep/anims.xml'),gfx,'ms')
                if ref is None:missing.append(name);continue
                path=source_tga(index,gfx,ref);im=read_tga(path);w,h=im.size;ox,oy=xy(ref.get('offset'));im.thumbnail((256,256),Image.Resampling.LANCZOS);rel=f'assets_converted/{eid}/pc-objects/{name.replace("/","__")}.png';save(im,work/rel);objects.append({'name':name,'file':rel,'x':ox,'y':oy,'w':w,'h':h})
            visual={'id':eid,'world':scene['world_size_pc'],'house':tiles,'objects':objects,'woody':actors['woody'],'neighbor':actors['neighbor'],'missing_objects':missing};write(ep/'visuals.json',visual)
            for f in [*tiles,*objects,*actors['woody'],*actors['neighbor']]:assert (work/f['file']).is_file()
            row={'id':eid,'rooms':len(game['rooms']),'recipes':len(game['combinations']),'house_tiles':len(tiles),'object_sprites':len(objects),'unmapped_object_ids':missing,'warnings':len(warns)};report['episodes'].append(row);print(eid,row['rooms'],row['recipes'],len(tiles),len(objects),'unmapped',len(missing),flush=True)
        write(work/'IMPORT-REPORT.json',report);work.rename(out)
    print('Data preparation completed. Not yet playable: original-only parity UI and special actor atlases are still needed.')
if __name__=='__main__':main()
