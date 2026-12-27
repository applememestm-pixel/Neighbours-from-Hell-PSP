#!/usr/bin/env python3
"""Normalize gameplay metadata from imported scenes and the shared generic object XML."""
from __future__ import annotations
import argparse,json,re,xml.etree.ElementTree as ET
from pathlib import Path

def walk(node):
    if isinstance(node,dict):
        yield node
        for c in node.get('children',[]):yield from walk(c)
def nodes(doc,tag):return [n for n in walk(doc) if n.get('tag')==tag]
def attrs(node):return dict(node.get('attributes',{}))
def pair(text,where):
    try:x,y=text.split('/',1);return [int(x),int(y)]
    except Exception as e:raise ValueError(f'{where}: invalid point {text!r}') from e
def et_ir(e):
    n={'tag':e.tag,'attributes':dict(sorted(e.attrib.items()))}
    if e.text and e.text.strip():n['text']=e.text.strip()
    children=[et_ir(x) for x in list(e)]
    if children:n['children']=children
    return n
def generic_doc(path):
    raw=path.read_bytes(); text=raw.decode('utf-16' if raw.startswith((b'\xff\xfe',b'\xfe\xff')) else 'cp1252')
    text=re.sub(r'^\s*<\?xml[^?]*\?>','',text,count=1)
    root=ET.fromstring('<nfh_document>'+text+'</nfh_document>')
    return {'tag':'nfh_document','children':[et_ir(x) for x in list(root)]}
def normalize_object(n):
    a=attrs(n);name=a.get('name')
    if not name:return None
    kids=n.get('children',[])
    return {'id':name,'kind':n.get('tag'),'gfx':a.get('gfx'),
      'flags':[attrs(x).get('name') for x in kids if x.get('tag')=='flag'],
      'hotspots':[{'name':attrs(x).get('name'),'offset_pc':pair(attrs(x)['offset'],f'{name}/hotspot')} for x in kids if x.get('tag')=='hotspot' and 'offset' in attrs(x)],
      'contents':[{'name':attrs(x).get('name'),'count':int(attrs(x).get('count','1'))} for x in kids if x.get('tag')=='content'],
      'stdactions':[attrs(x) for x in kids if x.get('tag')=='stdaction'],
      'actions':[attrs(x) for x in kids if x.get('tag')=='action']}
def import_scene(path,generic_objects):
    raw=json.loads(path.read_text(encoding='utf-8'));files=raw['files'];lev=files['level.xml']['scene_layout']
    rooms=[]
    for r in lev['rooms']:
        rooms.append({'id':r['id'],'offset_pc':r['offset_pc'],'walk_path_pc':r['walk_path_pc'],
          'object_ids':[x['attributes']['name'] for x in r.get('objects',[]) if x.get('attributes',{}).get('name')],
          'actors':[x['attributes'] for x in r.get('actors',[])],
          'doors':[x['attributes'] for x in r.get('doors',[])],
          'routes':[x['attributes'] for x in r.get('neighbors',[])],
          'source_attributes':r.get('source_attributes',{})})
    objects=[]
    for n in walk(files['objects.xml']['document']):
        if n.get('tag') in ('object','door','actor'):
            o=normalize_object(n)
            if o:objects.append(o)
    combos=[]
    for n in nodes(files['combine.xml']['document'],'combination'):
        a=attrs(n);combos.append({'target':a.get('name'),'trick':a.get('trick','false'),'attributes':a,
          'ingredients':[{'name':attrs(x).get('name'),'remove':attrs(x).get('remove','false')} for x in n.get('children',[]) if x.get('tag')=='ingredient']})
    tricks=[]
    for n in nodes(files['tricks.xml']['document'],'trick'):
        a=attrs(n);tricks.append({'name':a.get('name'),'quota':[int(a.get(f'quota{i}','0')) for i in range(1,5)]})
    triggers=[]
    tdoc=files['trigger.xml']['document']
    for actor_node in nodes(tdoc,'actor'):
        actor_name=attrs(actor_node).get('name','')
        for behavior_node in actor_node.get('children',[]):
            if behavior_node.get('tag')!='behavior':continue
            behavior_name=attrs(behavior_node).get('name','')
            for trigger_node in behavior_node.get('children',[]):
                if trigger_node.get('tag')!='trigger':continue
                t=attrs(trigger_node);t['behavior']=behavior_name
                if actor_name and not t.get('actor'):t['actor']=actor_name
                triggers.append(t)
    if not triggers:
        triggers=[attrs(n) for n in nodes(tdoc,'trigger')]
    episode_ids={o['id'] for o in objects};generic_ids={o['id'] for o in generic_objects}
    room_ids={r['id'] for r in rooms};contents={i['name'] for o in objects+generic_objects for i in o['contents']}
    actor_start=[{'room':r['id'],'position_pc':a.get('position_pc')} for r in rooms for a in r['actors'] if a.get('name','').lower()=='woody']
    known=set(episode_ids)|generic_ids|room_ids|contents
    trick_names={t['name'] for t in tricks};trigger_names={t.get('object') for t in triggers}
    all_inputs={i['name'] for c in combos for i in c['ingredients'] if i.get('name')}
    # Resolve recipe chains to a fixed point; room IDs are valid surface ingredients.
    unresolved={}
    for _ in range(len(combos)+1):
        changed=False
        for c in combos:
            target=c.get('target');a=c['attributes']; missing=[i['name'] for i in c['ingredients'] if i.get('name') not in known]
            target_ok=bool(target) and (target in episode_ids or target in generic_ids or a.get('wrong')=='true' or target in trick_names or target in trigger_names or target in all_inputs)
            c['reachable']=not missing and target_ok and a.get('wrong')!='true'
            c['unresolved_inputs']=missing
            if c['reachable'] and target not in known:known.add(target);changed=True
            unresolved[target or '<missing>']={'missing_inputs':missing,'target_definition_missing':bool(target and not (target in episode_ids or target in generic_ids) and a.get('wrong')!='true' and target not in trick_names and target not in trigger_names and target not in all_inputs)} if not c['reachable'] and a.get('wrong')!='true' else None
        if not changed:break
    unresolved_recipes=[{'target':c.get('target'),'ingredients':[i.get('name') for i in c['ingredients']],'missing_inputs':c.get('unresolved_inputs',[]),'target_definition_missing':bool(c.get('target') and c.get('target') not in episode_ids|generic_ids and c['attributes'].get('wrong')!='true' and c.get('target') not in trick_names and c.get('target') not in trigger_names and c.get('target') not in all_inputs)} for c in combos if not c.get('reachable') and c.get('attributes',{}).get('wrong')!='true']
    return {'schema':'nfh-gameplay-ir','version':1,'id':raw['id'],'world_size_pc':lev['world_size_pc'],'angry_time':lev.get('angry_time',0),
      'rooms':rooms,'objects':objects,'generic_objects':generic_objects,
      'room_object_ids':sorted({x for r in rooms for x in r['object_ids']}),
      'inventory_sources':sorted(contents),'combinations':combos,'tricks':tricks,'triggers':triggers,'woody_starts':actor_start,
      'unresolved_active_recipes':unresolved_recipes}
def validate(data):
    errors=[];warnings=[];rooms={r['id'] for r in data['rooms']};objs={o['id'] for o in data['objects']+data['generic_objects']}
    if not rooms:errors.append('no rooms')
    if not data['woody_starts']:errors.append('no Woody start position')
    routes={(r['id'],x.get('name'),x.get('doorin'),x.get('doorout')) for r in data['rooms'] for x in r['routes']}
    for r in data['rooms']:
        door_names={d.get('name') for d in r['doors']}
        for rt in r['routes']:
            dest=rt.get('name')
            if dest not in rooms:errors.append(f"{r['id']}: route target {dest!r} absent")
            elif rt.get('doorin') not in door_names:errors.append(f"{r['id']}: incoming door {rt.get('doorin')!r} absent")
            elif not any(a==dest and b==r['id'] and c==rt.get('doorout') and d==rt.get('doorin') for a,b,c,d in routes):errors.append(f"{r['id']}: non-reciprocal route to {dest}")
    for oi in data['room_object_ids']:
        if oi not in objs:errors.append(f"room instance {oi!r} has no object definition")
    for c in data['combinations']:
        if not c.get('ingredients'):errors.append(f"recipe {c.get('target')!r} has no ingredients")
    unresolved=data['unresolved_active_recipes']
    if unresolved:warnings.extend(f"unreachable source recipe {r['target']!r}: missing={r['missing_inputs']} target-definition-missing={r['target_definition_missing']}" for r in unresolved)
    missing_tricks=[t['name'] for t in data['tricks'] if t['name'] not in {c.get('target') for c in data['combinations']} and not any(c.get('target','').endswith('/'+str(t['name'])) for c in data['combinations'])]
    warnings.extend(f"trick quota {t!r} has no recipe target in this scene" for t in missing_tricks)
    return errors,warnings

def main():
    ap=argparse.ArgumentParser();ap.add_argument('source',type=Path);ap.add_argument('output',type=Path);ap.add_argument('--generic-objects',type=Path,required=True);a=ap.parse_args()
    gdoc=generic_doc(a.generic_objects);generic=[o for n in walk(gdoc) if n.get('tag') in ('object','actor','door') if (o:=normalize_object(n))]
    a.output.mkdir(parents=True,exist_ok=True);errors=[];warnings=[];count=0;unreachable=0
    for p in sorted(a.source.glob('*/scene.json')):
        d=import_scene(p,generic);es,ws=validate(d);count+=1;unreachable+=len(d['unresolved_active_recipes'])
        errors.extend(f'{d["id"]}: {x}' for x in es);warnings.extend(f'{d["id"]}: {x}' for x in ws)
        (a.output/f'{d["id"]}.gameplay.json').write_text(json.dumps(d,ensure_ascii=False,indent=2,sort_keys=True)+'\n',encoding='utf-8')
    report={'episodes':count,'errors':errors,'warnings':warnings,'unreachable_active_recipes':unreachable}
    (a.output/'import-report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print(f'imported {count} episodes; structural errors={len(errors)} warnings={len(warnings)} unreachable active recipes={unreachable}')
    for x in errors[:30]:print('ERROR',x)
    for x in warnings[:20]:print('WARN',x)
    return 1 if errors or count!=17 else 0
if __name__=='__main__':raise SystemExit(main())
