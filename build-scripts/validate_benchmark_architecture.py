#!/usr/bin/env python3
"""Regression tests for the actual committed benchmark JSON, without Pillow."""
from collections import Counter, defaultdict
import hashlib
import json
import re
from benchmark_architecture import (
    ROOT, TOWER, LAB, T_PREFIX, B_PREFIX, PARAM, PARAMETER, VARIANTS,
    Blueprint, DEFS, decode, floor_data, inside_walk, pass_f
)

def payload_hash(objects):
    """Compare every gameplay record except the relocated local coordinates."""
    records = []
    for o in objects:
        for kind, entries in o.items():
            if kind.startswith('place_') and isinstance(entries, list):
                for a in entries:
                    records.append(json.dumps([kind, {k:v for k,v in a.items() if k not in ('x','y')}],sort_keys=True))
    return hashlib.sha256('\n'.join(sorted(records)).encode()).hexdigest()

def validate():
    expected=json.loads((ROOT/'build-scripts/benchmark_payload_manifest.json').read_text(encoding='utf-8'))
    levels={};seen_payload=set();sprites=set();encounters=0;geometry=defaultdict(set)
    for mod in (TOWER,LAB):
        data=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text(encoding='utf-8'))
        if mod==LAB:
            wrappers=[e for e in data if str(e.get('om_terrain','')).startswith(B_PREFIX+'_')]
            for e in wrappers:
                o=e['object'];selector=o['place_nested'][0]['chunks'][0]
                assert o['parameters']=={PARAM:PARAMETER},e['om_terrain']
                assert selector['switch']=={'param':PARAM,'fallback':'annex'}
                assert list(selector['cases'])==VARIANTS and selector['default']==selector['cases']['annex']
            assert len(wrappers)==32,len(wrappers)
        for _,variant,z,level in floor_data(mod):
            key=f'{mod}/{variant}/{z}';T={};F={};mobs=0
            for (cx,cy),obj in level.items():
                assert len(obj['rows'])==24 and all(len(r)==24 for r in obj['rows']),key
                t,f=decode(obj)
                assert all(i in DEFS for i in list(t.values())+list(f.values())),key
                T.update({(cx*24+x,cy*24+y):i for (x,y),i in t.items()})
                F.update({(cx*24+x,cy*24+y):i for (x,y),i in f.items()})
                for kind,ls in obj.items():
                    if not kind.startswith('place_'):continue
                    for a in ls:
                        x,y=a['x'],a['y']
                        assert isinstance(x,int) and isinstance(y,int) and 0<=x<24 and 0<=y<24,(key,kind,a)
                        if kind=='place_monster':
                            assert inside_walk(t[x,y]) and pass_f(f.get((x,y))),(key,a,t[x,y],f.get((x,y)))
                            assert 'monster' in a or 'group' in a,(key,a)
                            mobs+=1
            p=Blueprint(1,1,'t_floor');p.t=T;p.f=F
            comps=p.components()
            assert len(comps)==1,(key,sorted(map(len,comps),reverse=True))
            assert not any(q in F for q,t in T.items() if 'stairs_' in t),key
            levels[mod,variant,z]=T
            if key in expected:
                assert payload_hash(level.values())==expected[key],f'Existing payload changed: {key}'
                seen_payload.add(key)
            if mod==TOWER and z>=0:
                counts=Counter(F.values());roof=z=={'v1':6,'v2':7,'v3':5}[variant]
                assert counts['f_ec_vc_hvac']==int(roof) and counts['f_ec_vc_emergency_cabinet']==int(not roof),key
            if z<({'v1':6,'v2':7,'v3':5}[variant] if mod==TOWER else 4):assert mobs>0,key
            encounters+=mobs;sprites.update(T.values());sprites.update(F.values())
            geometry[mod,z].add(tuple(sorted(q for q,t in T.items() if 'wall' in t or 'door' in t)))
    assert seen_payload==set(expected),set(expected)-seen_payload
    assert len(levels)==55,len(levels)
    pairs=0
    for (mod,v,z),t in levels.items():
        above=levels.get((mod,v,z+1),{})
        up={q for q,i in t.items() if i=='t_stairs_up'}
        down={q for q,i in above.items() if i=='t_stairs_down'}
        assert up==down,(mod,v,z,up,down)
        pairs+=len(up)
    for (mod,z),layouts in geometry.items():
        if z<=4:assert len(layouts)==(3 if mod==TOWER else 4),(mod,z,len(layouts))
    print(f'Benchmark regression passed: {len(levels)} floors, {pairs} aligned stair pairs, {encounters} direct encounter records, {len(sprites)} terrain/furniture IDs, {len(expected)} preserved gameplay payloads.')

if __name__=='__main__':
    validate()
