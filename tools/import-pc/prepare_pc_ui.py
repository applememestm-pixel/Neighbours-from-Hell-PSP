#!/usr/bin/env python3
"""Generate a local alternative v40 UI and atlas pack from the owner's PC files.
The menu/HUD is newly drawn and optionally includes supplied original local TGA
art. No downloaded content, old PSP resource bundles, or audio are used.
"""
from __future__ import annotations
import argparse, json, re, shutil, subprocess, sys, tempfile, math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageOps
from prepare_pc_data import input_bundles,safe_extract,read_tga,save,xy,xml_obj,frame_ref,source_tga
from pc_xml_import import parse_xml

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent.parent
EP=['level_DIY','level_art','level_barbecue','level_bath','level_fitness','level_hunter','level_laundry','level_mail','level_peep','level_piano','level_pie','level_pig','level_sofa','level_suntan','tutorial_1','tutorial_2','tutorial_3']
ORDER=[14,15,16,8,12,7,10,9,3,1,13,11,2,6,4,0,5]
SLOTS=[[71,39],[111,39],[151,39],[71,84],[111,84],[151,84],[191,84],[71,113],[111,113],[71,158],[111,158],[151,158],[191,158],[71,203],[111,203],[151,203],[191,203]]
COL={'bg':'#101815','box':'#22332c','stroke':'#37594c','muted':'#a5c7b9','white':'#ecf7ef','accent':'#86d8a9'}

def quant(im):return im.quantize(colors=256,method=Image.Quantize.FASTOCTREE).convert('RGBA')
def geometry(im,w,h):return im.resize((w,h),Image.Resampling.LANCZOS)

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('source',type=Path);ap.add_argument('prepared_data',type=Path);ap.add_argument('--font-dir',type=Path,default=Path('/usr/share/fonts/noto'));a=ap.parse_args();src=a.source.resolve();base=a.prepared_data.resolve()
 if not (base/'IMPORT-REPORT.json').is_file():ap.error('provide a fresh prepare_pc_data.py output folder')
 report=json.loads((base/'IMPORT-REPORT.json').read_text());par=base/'assets_converted/parity';studio=base/'assets_converted/studio';par.mkdir(exist_ok=True);studio.mkdir(exist_ok=True)
 missing=[];found=0
 def font(sz,bold=False):return ImageFont.truetype(str(a.font_dir/('NotoSans-Bold.ttf' if bold else 'NotoSans-Regular.ttf')),sz)
 def label(im,x,y,text,sz=12,fill=None,bold=False,anchor='mm'):
  ImageDraw.Draw(im).text((x,y),str(text),font=font(sz,bold),fill=fill or COL['white'],anchor=anchor)
 def rect(im,xy,fill=None,outline=None):ImageDraw.Draw(im).rounded_rectangle(xy,radius=4,fill=fill or COL['box'],outline=outline or COL['stroke'])
 def image(w,h,fill=None):return Image.new('RGBA',(w,h),fill or COL['bg'])
 with tempfile.TemporaryDirectory(prefix='.nfh-ui-',dir=base.parent) as td:
  tmp=Path(td);bundles=input_bundles(src,tmp);g=tmp/'gamedata';x=tmp/'gfxdata';safe_extract(bundles['gamedata.bnd'],g,'.xml');safe_extract(bundles['gfxdata.bnd'],x,'.tga')
  import hashlib
  for k,p in bundles.items():
   if hashlib.sha256(p.read_bytes()).hexdigest()!=report['original_bnd_sha256'][k]:raise ValueError('different original input than data stage')
  index={p.relative_to(x).as_posix().casefold():p for p in x.rglob('*') if p.is_file()}
  def original(path):
   p=index.get(path.casefold());return read_tga(p) if p else None
  def paste_img(im,key,rect):
   z=original(key)
   if z is not None:im.alpha_composite(geometry(z,rect[2],rect[3]),rect[:2]);return True
   return False
  def savepar(im,name,clut=False):save(quant(im) if clut else im,par/name)
  # The startup screens have a deliberately original, asset-independent design.
  l=image(480,272);label(l,240,43,'CeZeOs / Neighbours from Hell',18,bold=True);label(l,240,74,'Choose language / Выбери язык',12);rect(l,(146,104,336,128));rect(l,(146,144,336,168));label(l,240,116,'English');label(l,240,156,'Русский');label(l,240,224,'↑  ↓    X — OK',12);save(l,studio/'languages.png')
  for lang in ('ru','en'):
   im=image(480,272);label(im,240,50,'Неофициальный фан-порт' if lang=='ru' else 'Unofficial fan port',19,bold=True);label(im,240,93,'VPST from CeZeOs™ / dntrnk (MIT)',14);label(im,240,124,'Оригинальная игра: THQ Nordic' if lang=='ru' else 'Original game rights: THQ Nordic',12);label(im,240,163,'Локальные игровые ресурсы пользователя' if lang=='ru' else 'Owner-supplied local game resources',12,fill=COL['muted']);label(im,240,220,'X — продолжить' if lang=='ru' else 'X — continue',12);save(im,studio/f'warning_{lang}.png')
  # Main menu and selectable individual states. The owner-supplied background is dimmed for legibility.
  bg=original('gui/main/mainmenu.tga');
  if bg is None:bg=image(480,272)
  else:bg=ImageOps.fit(bg,(480,272));bg=Image.blend(bg,image(480,272),.62)
  for lang in ('ru','en'):
   folder=par/('en' if lang=='en' else '');folder.mkdir(parents=True,exist_ok=True);ru=lang=='ru'
   im=bg.copy();label(im,240,40,'NEIGHBOURS FROM HELL',21,bold=True);label(im,240,66,'CeZeOs • PSP fan port',13,fill=COL['accent']);save(im,folder/'main.png')
   for name,labels in [('main_buttons',['Играть','Авторы','Выход'] if ru else ['Play','Credits','Quit']),('pause_buttons',['Продолжить','Заново','Эпизоды','Меню'] if ru else ['Resume','Retry','Episodes','Menu'])]:
    atlas=Image.new('RGBA',(450,24*len(labels)))
    for idx,t in enumerate(labels):
     for st in range(3):
      rect(atlas,(150*st+1,24*idx+1,150*st+148,24*idx+22),['#25362f','#46795e','#30573f'][st]);label(atlas,150*st+75,24*idx+12,t,11,bold=st!=0)
    save(atlas,folder/(name+'.png'))
   im=image(240,272);label(im,120,42,'Пауза' if ru else 'Paused',20,bold=True);save(im,folder/'pause.png')
   im=image(480,272);label(im,240,36,'VPST from CeZeOs™',24,fill=COL['accent'],bold=True);label(im,240,82,'Основа: dntrnk (MIT)' if ru else 'Fan-port base: dntrnk (MIT)',16);label(im,240,112,'Оригинальная игра: JoWooD / THQ Nordic' if ru else 'Original game: JoWooD / THQ Nordic',13);label(im,240,220,'X / O — назад' if ru else 'X / O — back',12);save(im,folder/'credits.png')
   timer=image(200,40)
   for st in range(2):label(timer,100,10+st*20,('Время: '+('вкл.' if st else 'выкл.') if ru else 'Timer: '+('on' if st else 'off'))+' · SELECT',12)
   save(timer,folder/'time_option.png')
   # Episode grid and full-color artwork from original supplied TGA icons.
   sel=image(480,272);label(sel,120,15,'Эпизоды' if ru else 'Episodes',14,bold=True);icons=Image.new('RGBA',(240,261))
   for idx,eid in enumerate(EP):
    key='tut'+eid[-1] if eid.startswith('tutorial') else eid.split('_',1)[1].lower()
    for st,suf in enumerate(('normal','normal_hover','normal_pressed')):
     z=original(f'gui/main/button_{key}_{suf}.tga');cell=idx*3+st;xx=cell%6*40;yy=cell//6*29
     if z is not None:icons.alpha_composite(geometry(z,40,29),(xx,yy))
     else:rect(icons,(xx,yy,xx+39,yy+28));label(icons,xx+20,yy+14,idx+1,12)
    pos=ORDER.index(idx);cell=idx*3;sel.alpha_composite(icons.crop((cell%6*40,cell//6*29,cell%6*40+40,cell//6*29+29)),tuple(SLOTS[pos]))
   label(sel,120,249,'X — OK   O — назад' if ru else 'X — OK   O — back',10);save(sel,folder/'selector.png');save(icons,folder/'icons.png')
   for idx,eid in enumerate(EP):
    detail=image(240,272);rect(detail,(8,18,232,254));label(detail,120,18,'Эпизод' if ru else 'Episode',11)
    data=parse_xml(g/'dialogs/briefing'/f'{eid}.xml')[0];lines={n.get('name'):n.get('text') for n in data.iter('string')};title=lines.get('pictext') or eid if ru else eid.replace('level_','').replace('_',' ').title()
    fname='gui/main/'+eid+'.tga';z=original(fname) or original('gui/main/level_tut.tga') if eid.startswith('tutorial') else original(fname)
    if z is not None:detail.alpha_composite(geometry(z,154,82),(13,29))
    label(detail,90,118,str(title)[:28],9,bold=True);label(detail,120,222,'Результат' if ru else 'Result',11);save(detail,folder/f'detail_{idx}.png')
    b=image(157,139,fill=COL['box']);text=lines.get('briefing','') if ru else 'Observe the neighbour. Collect objects and use the available combinations. Avoid getting caught.';words=(text or '').split();draw=ImageDraw.Draw(b);f=font(9);cur='';y=2
    for w in words:
     cand=(cur+' '+w).strip()
     if draw.textlength(cand,font=f)>151 and cur:draw.text((3,y),cur,font=f,fill=COL['white']);y+=12;cur=w
     else:cur=cand
     if y>=125:break
    if cur and y<135:draw.text((3,y),cur,font=f,fill=COL['white'])
    save(quant(b),folder/f'brief_{idx}.png')
   # Neutral record and result overlays.
   blank=image(97,14,fill=COL['box']);save(blank,folder/'record_blank.png');digits=Image.new('RGBA',(12*8,12));
   for i,t in enumerate('0123456789%/'):label(digits,i*8+4,6,t,9)
   save(digits,folder/'record_digits.png')
   r=image(275,396,fill=COL['box'])
   for i,t in enumerate(['Попробуй ещё' if ru else 'Try again','Эпизод пройден' if ru else 'Episode completed']):label(r,137,198*i+45,t,19,bold=True);label(r,95,198*i+104,'Пакости' if ru else 'Tricks',12);label(r,95,198*i+134,'Результат' if ru else 'Score',12)
   save(r,folder/'result_bg.png');bt=image(144,32)
   for st in range(2):
    for j,t in enumerate(['Заново','Далее'] if ru else ['Retry','Next']):rect(bt,(j*72,st*16,j*72+71,st*16+15),COL['stroke'] if st else COL['box']);label(bt,j*72+36,st*16+8,t,9)
   save(bt,folder/'result_btn.png')
  # Create actual v40 generic actor atlases based on the open-source mapping table.
  for f,actor,out in [('woody-generic.c','woody','woody.png'),('neighbour-generic.c','neighbor','neighbor.png'),('neighbour-sofa.c','neighbor','npc_sofa.png'),('neighbour-sofa1.c','neighbor','npc_sofa1.png'),('neighbour-binoculars.c','neighbor','npc_binoculars.png')]:
   arr=re.findall(r'\{\s*([\d, \-]+)\}\s*,?\s*//\s*([\w]+)',(HERE/'maps'/f).read_text());atlas=Image.new('RGBA',(512,512));n=0
   for row,name in arr:
    xx,yy,w,h,*_=map(int,row.split(','));pref='w_' if actor=='woody' else 'n_';m=re.fullmatch(r'(.+?)_(\d+)',name)
    if not m:continue
    stem,i=m.groups();stem=stem.removeprefix(pref);si=int(i);patterns=[f'{actor}/{pref}{stem}_{si:04d}.tga']
    if f=='neighbour-sofa.c':patterns.extend([f'neighbor/n_{stem}_{si:04d}.tga',f'lir/sofa/n_{stem}_{si:04d}.tga'])
    if f=='neighbour-sofa1.c':patterns.extend([f'lir/sofa/n_{stem}_{si:04d}.tga'])
    if f=='neighbour-binoculars.c':patterns.extend([f'kit/binoculars/n_{stem}_{si:04d}.tga',f'kit/binoculars_glue/n_{stem}_{si:04d}.tga'])
    z=next((q for key in patterns if (q:=original(key)) is not None),None)
    if z is None:missing.append(f'{out}:{name}');continue
    if z.getbbox():z=z.crop(z.getbbox())
    atlas.alpha_composite(geometry(z,w,h),(xx,yy));n+=1
   found+=n;savepar(atlas,out,clut=True);print('actor atlas',out,n,'/',len(arr),flush=True)
  # Native original door/pet/sneak animation generation copied from prior local pipeline.
  # Renamed headers are generated in a temporary scratch folder, not used to alter the release executable.
  scratch=tmp/'animation-build';scratch.mkdir();(scratch/'assets_converted').mkdir();(scratch/'assets_converted/parity').mkdir()
  for script in ['original_doors.py','original_sneak.py','original_pets.py']:
   subprocess.run([sys.executable,str(HERE/script),str(tmp)],cwd=scratch,check=True)
  for p in (scratch/'assets_converted/parity').glob('*.png'):shutil.copyfile(p,par/p.name)
  for key in ['door_anim_v31.h','sneak_anim_v31.h','house_anim_v24.h']:
   if (scratch/key).read_text()!=(ROOT/'source'/key).read_text():raise ValueError('generated original animation layout differs from pinned executable: '+key)
  # Wardrobe original native animation, using the existing source-code frame rectangles.
  w=Image.new('RGBA',(512,246));arr=re.search(r'wardrobe_frames\[20\]\[6\]=\{(.*?)\};',(ROOT/'source/wardrobe_anim_v31.h').read_text(),re.S).group(1)
  for i,d in enumerate(re.findall(r'\{(.*?)\}',arr)):
   xx,yy,tw,th,*_=map(int,d.split(','));z=original(f'anc/wardrobe/w_hide_wardrobe_{i:04d}.tga');w.alpha_composite(geometry(z,tw,th),(xx,yy))
  savepar(w,'wardrobe_anim.png')
  # A clean original static wardrobe is the final source frame, not the entering actor.
  z=original('anc/wardrobe/w_hide_wardrobe_0019.tga')
  for p in (base/'runtime_data/episodes').glob('*/visuals.json'):
   v=json.loads(p.read_text());change=False
   for obj in v['objects']:
    if obj['name']=='anc/wardrobe':
     dest=base/obj['file'];save(z,dest);obj['x'],obj['y'],obj['w'],obj['h']=328,249,92,141;change=True
   if change:p.write_text(json.dumps(v,ensure_ascii=False,separators=(',',':'))+'\n')
  # A lightweight original HUD, genuine supplied inventory icons, numeric and prompt font atlases.
  hud=Image.new('RGBA',(512,128));hud.alpha_composite(image(480,80,fill='#15241e'),(0,0))
  for i in range(4):paste_img(hud,f'gui/ingame/mb_head_{i:02d}.tga',(47*i,80,44,42))
  # Core numbers render separately from the HUD. Context prompts use this font atlas.
  label(hud,386,16,'TIMER',10);label(hud,379,47,'TRICKS',9);label(hud,351,64,'SCORE',9);savepar(hud,'ingameui.png',clut=True)
  names=re.search(r'inventory_names\[\]=\{(.*?)\};',(ROOT/'source/parity_assets.h').read_text(),re.S).group(1);names=re.findall(r'"([^"]+)"',names);inv=[Image.new('RGBA',(495,510)),Image.new('RGBA',(495,510))]
  for i,name in enumerate(names):
   for st,suf in enumerate(('hov','norm','pres')):
    cell=i*3+st;row,col=divmod(cell,11);page,r=divmod(row,15);xx,yy=col*45,r*34;z=original(f'gui/inv/i_{name}_{suf}.tga')
    rect(inv[page],(xx,yy,xx+44,yy+33),'#32583e' if st==0 else COL['box'])
    if z is not None:inv[page].alpha_composite(geometry(z,45,34),(xx,yy))
    else:label(inv[page],xx+22,yy+17,name[:7],7)
  for i,im in enumerate(inv):savepar(im,f'items{i+1}.png',clut=True)
  bt=Image.new('RGBA',(46,46));label(bt,34,34,'O',14);savepar(bt,'buttons.png',clut=True)
  d=Image.new('RGBA',(14*16,66))
  for row in range(3):
   for i,t in enumerate('0123456789%/:-'):label(d,i*16+8,row*22+11,t,13,bold=True)
  savepar(d,'digits.png')
  aimg=Image.new('RGBA',(16,65),'#e46d56');savepar(aimg,'angrybar.png')
  glyphs=re.findall(r'\{(\d+),(\d+),(\d+),(\d+)\}',(ROOT/'source/prompt_font.h').read_text());im=Image.new('RGBA',(256,max(int(y) for _,_,y,_ in glyphs)+20))
  for code,xx,yy,adv in glyphs:label(im,int(xx),int(yy)+1,chr(int(code)),9,anchor='lt')
  savepar(im,'prompt_font.png')
  # Tutorial explanations are original text instructions, not copied fan resource art.
  tips=['Move using directional pad','Go to the door and press Cross','Choose another room','Open the wardrobe','Use Square to inspect','Hide with Circle','Find the drawer','Press Cross to take the item','Triangle opens inventory','Square uses selected item','Circle hides you','Stay away from the neighbour']
  for i,t in enumerate(tips):
   im=image(264,40,fill='#24392d');label(im,132,20,t,10);savepar(im,f'tutorial_{i}.png')
  # Code-only bootstrap has no embedded proprietary asset. Generate selector cache from fresh local art.
  subprocess.run([sys.executable,str(ROOT/'tools/make_selector_atlases.py'),str(base),str(base)],check=True)
  shutil.copyfile(ROOT/'binary/EBOOT.PBP',base/'EBOOT.PBP')
  report['ui']={'type':'original-only regenerated alternative UI (not reference demo pixel parity)','actor_frames':found,'unmapped_actor_frames':missing,'audio':'none','credits_warning':'original neutral local UI','intro':'optional absent'}
  report['limits']='Fresh candidate, emulator test required; source original art differs from legacy fan-port parity.';(base/'IMPORT-REPORT.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
 print('Local fresh candidate prepared. Audio absent; no external material downloaded.')
if __name__=='__main__':main()
