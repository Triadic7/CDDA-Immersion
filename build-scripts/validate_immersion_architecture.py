#!/usr/bin/env python3
"""Validate generated room and location content without launching or building CDDA."""
import collections
import json
import pathlib
import re
import subprocess
from PIL import Image
from apply_immersion_architecture import (
    ROOT,MODS,BASE,DEFS,walk,comps,connectivity,pass_t,pass_f,protected_points
)
from generate_immersion_rooms import canonical
from refine_immersion_architecture import decode

def check(condition,message):
    if not condition:errors.append(message)
errors=[];counts=collections.Counter();used=set();groups=set();monsters=set()
defs=list((ROOT/'data/json').rglob('*.json'))+[p for m in MODS+['immersion_furniture_core'] for p in (ROOT/'data/mods'/m).glob('*.json')]
for p in defs:
    try:a=json.loads(p.read_text())
    except (ValueError,UnicodeError):continue
    if not isinstance(a,list):continue
    for v in a:
        if not isinstance(v,dict):continue
        if v.get('type')=='item_group':groups.add(v.get('id'))
        if v.get('type')=='MONSTER':monsters.add(v.get('id'))
core=ROOT/'data/mods/immersion_furniture_core'
catalog={v['id'] for v in json.loads((core/'furniture.json').read_text())}
manifest=json.loads((ROOT/'build-scripts/immersion_room_manifest.json').read_text())
templates={v['nested_mapgen_id']:v['object'] for v in json.loads((core/'architectural_rooms.json').read_text())}
scenes=json.loads((core/'architectural_scenes.json').read_text())
room_used=set()
for r in manifest['rooms']:
    check(len({canonical(l['furniture']) for l in r['layouts']})==4,'rotational duplicate '+r['id'])
    for l in r['layouts']:
        o=templates[l['id']];check(o['mapgensize']==[7,7] and len(o['rows'])==7 and all(len(row)==7 for row in o['rows']),l['id']+' size')
        F={(x,y):o['furniture'][c] for y,row in enumerate(o['rows']) for x,c in enumerate(row) if c in o['furniture']}
        check(F=={(x,y):f for x,y,f in l['furniture']},l['id']+' manifest mismatch')
        check(all(x not in {0,6} and y not in {0,6} for x,y in F),l['id']+' perimeter')
        free={(x,y) for x in range(7) for y in range(7) if pass_f(F.get((x,y)))}
        check(len(comps(free))==1,l['id']+' disconnected usable space')
        check(all(v in DEFS for v in F.values()),l['id']+' furniture reference')
        room_used.update(F.values())
        check(r['loot'] in groups and r['monster'] in monsters,l['id']+' encounter/loot reference')
        for v in o.get('terrain',{}).values():check(v in DEFS,l['id']+' light ID')
check(len(templates)==600 and len(manifest['rooms'])==150 and len(manifest['collections'])==15 and len(scenes)==60,'room library totals')
check(room_used==catalog,'missing library furniture '+str(catalog-room_used))
# Distinct variants counted by geometry, not arbitrary IDs.
check(len({canonical(l["furniture"]) for r in manifest["rooms"] for l in r["layouts"]})==600,"globally duplicated rotated room layout")
counts['library layouts']=len(templates);counts['library furniture']=len(room_used)
counts['scene layouts']=len(scenes);counts['arrangement geometries']=len({tuple(map(tuple,a)) for variants in manifest['arrangements'].values() for a in variants})
# All original mapgen definitions and placements must survive. Extra variants
# appear immediately after the first original; compare each to its source.
for mod in MODS:
    path=ROOT/'data/mods'/mod/'mapgen.json'
    old=json.loads(subprocess.check_output(['git','show',BASE+':'+str(path.relative_to(ROOT))],cwd=ROOT));new=json.loads(path.read_text())
    def key(v):return json.dumps([v.get('om_terrain'),v.get('nested_mapgen_id'),v.get('update_mapgen_id')],sort_keys=True)
    a=collections.defaultdict(list);b=collections.defaultdict(list)
    for v in old:a[key(v)].append(v)
    for v in new:b[key(v)].append(v)
    check(set(a)==set(b),mod+' mapgen key set')
    whole=collections.defaultdict(list)
    for k,orig in a.items():
        cur=b[k];extra=len(cur)-len(orig);check(extra>=0,mod+' dropped '+k)
        if extra<0:continue
        pairs=[(orig[0],v) for v in cur[:extra+1]]+list(zip(orig[1:],cur[extra+1:]))
        counts['additional variants']+=extra
        for i,(be,af) in enumerate(pairs):
            o=be.get('object',{});n=af.get('object',{});label=f'{mod}:{k}:{i}'
            check(be.get('weight',1000)==af.get('weight',1000),label+' weight mismatch')
            for field,val in o.items():
                if field.startswith('place_') and isinstance(val,list):
                    check(n.get(field,[])[:len(val)]==val,label+' changed old '+field)
            counts['baseline guaranteed encounters']+=sum(v.get('chance')==100 for v in o.get('place_monster',[]))
            if not o.get('rows'):continue
            check(len(o['rows'])==len(n['rows']) and all(len(a)==len(b) for a,b in zip(o['rows'],n['rows'])),label+' dimensions')
            T,F=decode(n);oldT,oldF=decode(o)
            # Existing glass aliases are mechanically unchanged.
            normal=lambda t:'t_reinforced_glass_lab' if t=='t_imm_reinforced_glass_lab' else t
            oldT={q:normal(t) for q,t in oldT.items()}
            normalized={q:normal(t) for q,t in T.items()}
            for q,t in oldT.items():
                if any(v in str(t) for v in ('stairs','elevator','ladder','door','window','open_air','roof','water')):
                    check(normalized[q]==t,label+' protected terrain '+str(q))
                    if 'stairs' in str(t) or 'elevator' in str(t):counts['vertical transition cells']+=1
            for q,f in F.items():
                if f.startswith('f_imm_'):
                    check(f in catalog,label+' unknown furniture '+f);used.add(f)
            for q,t in T.items():
                if str(t).startswith('t_imm_'):check(t in DEFS,label+' unknown terrain '+t)
            for v in n.get('place_monster',[])[len(o.get('place_monster',[])):]:
                q=v['x'],v['y'];check(q in T and pass_t(T[q]) and pass_f(F.get(q)),label+' new spawn obstructed '+str(q))
                check(v.get('monster') in monsters,label+' unknown monster')
                counts['new encounter records']+=1
            for v in n.get('place_items',[])[len(o.get('place_items',[])):]:
                check(v.get('item') in groups,label+' unknown item group')
                counts['new loot records']+=1
            mt=re.fullmatch(r'(ec_vc_residential_v\d+)_(\d+)_(\d+)_z(\d+)',str(af.get('om_terrain')))
            if mt and int(mt[4])>0:
                whole[(mt[1],mt[4])].append((int(mt[2]),int(mt[3]),oldT,oldF,T,F))
            else:
                check(connectivity(comps(walk(oldT,oldF)),T,F),label+' prior accessible components split')
                counts['chunk connectivity checks']+=1
                w=len(n['rows'][0]);h=len(n['rows'])
                check(all(normalized[q]==oldT[q] for q in T if q[0] in {0,w-1} or q[1] in {0,h-1}),label+' seam changed')
            counts['row layouts']+=1
    # Whole tower floors are checked as one connected map, including internal seams.
    for name,parts in whole.items():
        ot={};of={};nt={};nf={}
        for x,y,a1,a2,b1,b2 in parts:
            for d,source in [(ot,a1),(of,a2),(nt,b1),(nf,b2)]:
                d.update({(q[0]+24*x,q[1]+24*y):v for q,v in source.items()})
        check(connectivity(comps(walk(ot,of)),nt,nf),'floor connectivity '+str(name))
        check(all(nt[q]==ot[q] for q in ot if any(n not in ot for n in [(q[0]-1,q[1]),(q[0]+1,q[1]),(q[0],q[1]-1),(q[0],q[1]+1)])),'exterior seam '+str(name))
        counts['whole floor connectivity checks']+=1
    counts['packs']+=1
check(used==catalog,'unused furniture in actual location rows: '+str(catalog-used))
counts['custom furniture in location rows']=len(used)
# Validate the custom atlases, including global indices after earlier PNG sheets.
for mod in MODS+['immersion_furniture_core']:
    folder=ROOT/'data/mods'/mod;config=folder/'mod_tileset.json'
    if not config.exists():continue
    ids=set()
    for obj in json.loads(config.read_text()):
        offset=0
        for atlas in obj['tiles-new']:
            with Image.open(folder/atlas['file']) as im:
                w,h=atlas.get('sprite_width',32),atlas.get('sprite_height',32)
                cap=(im.width//w)*(im.height//h)
                check(im.width%w==0 and im.height%h==0,mod+' atlas dimension')
                def sprite(v):
                    for k in ('fg','bg'):
                        a=v.get(k,[]);a=a if isinstance(a,list) else [a]
                        for s in a:
                            if isinstance(s,dict):s=s.get('sprite',[])
                            for idx in s if isinstance(s,list) else [s]:
                                if isinstance(idx,int) and idx>=0:
                                    check(offset<=idx<offset+cap,mod+' sprite index '+str(idx))
                    for sub in v.get('additional_tiles',[]):sprite(sub)
                for t in atlas['tiles']:
                    ids.update(t['id'] if isinstance(t['id'],list) else [t['id']]);sprite(t)
                offset+=cap;counts['custom atlas sheets']+=1
    mfile=folder/'monsters.json'
    if mfile.exists():
        for m in json.loads(mfile.read_text()):
            if m.get('type')=='MONSTER':
                check(m['id'] in ids,mod+' missing monster sprite '+m['id'])
                counts['custom monster sprites']+=1
print(json.dumps(dict(counts),indent=2))
if errors:
    print('ERRORS',len(errors));print('\n'.join(errors[:50]));raise SystemExit(1)
print('Architecture static validation passed; engine not run.')
