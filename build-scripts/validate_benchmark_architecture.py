#!/usr/bin/env python3
"""Validate integrated architecture manifests against actual registered mapgen.
This is intentionally offline: engine initialization and smoke tests remain
required before distributing a Windows package.
"""
from pathlib import Path
from collections import defaultdict,Counter
import json,hashlib,struct
ROOT=Path(__file__).resolve().parents[1]
MANIFEST=ROOT/'build-scripts/architecture30_manifest.json'
def index(entries):
    direct=defaultdict(list);nested={}
    for entry in entries:
        keys=entry.get('om_terrain',[])
        for key in [keys] if isinstance(keys,str) else keys:direct[key].append(entry['object'])
        if 'nested_mapgen_id' in entry:
            assert 'method' not in entry,entry['nested_mapgen_id']
            nested[entry['nested_mapgen_id']]=entry['object']
    return direct,nested
def resolve(indices,key,seed):
    direct,nested=indices
    o=direct[key][seed%len(direct[key])]
    for nested_entry in o.get('place_nested',[]):
        if nested_entry.get('chunks') and isinstance(nested_entry['chunks'][0],dict) and 'cases' in nested_entry['chunks'][0]:
            cases=list(nested_entry['chunks'][0]['cases'].values());return nested[cases[seed%len(cases)]]
    return o
def digest(value):
    return hashlib.sha256(json.dumps(value,ensure_ascii=False,sort_keys=True,separators=(',',':')).encode('utf-8')).hexdigest()
def snapshot(indices,record):
    terrain={};furniture={};payload=[];geometry=[]
    for x,y,key in record['points']:
        o=resolve(indices,key,record['seed'])
        assert len(o['rows'])==24 and all(len(r)==24 for r in o['rows']),(record['name'],key)
        for j,row in enumerate(o['rows']):
            for i,s in enumerate(row):
                q=(x*24+i,y*24+j);terrain[q]=o['terrain'].get(s,o.get('fill_ter'));f=o.get('furniture',{}).get(s)
                if f and f!='f_null':furniture[q]=f
        for k,v in o.items():
            if k.startswith('place_') and isinstance(v,list):
                for a in v:
                    if not isinstance(a,dict):continue
                    for axis in ('x','y'):
                        if axis in a:
                            coords=a[axis] if isinstance(a[axis],list) else [a[axis]]
                            assert all(isinstance(q,int) and 0<=q<24 for q in coords),(key,k,a)
                    payload.append([x,y,k,a])
        geometry.append([x,y,o['rows'],o['terrain'],o.get('furniture',{})])
    assert not any(q in furniture for q,t in terrain.items() if t in ('t_stairs_up','t_stairs_down')),(record['name'],record['z'])
    return terrain,furniture,digest(geometry),digest(payload)
def main():
    manifest=json.loads(MANIFEST.read_text(encoding='utf-8'));indices={};definitions=set()
    for folder in (ROOT/'data/json/furniture_and_terrain',ROOT/'data/mods'):
        for p in folder.rglob('*.json'):
            try:entries=json.loads(p.read_text(encoding='utf-8-sig'))
            except (OSError,ValueError):continue
            if not isinstance(entries,list):continue
            for o in entries:
                if isinstance(o,dict) and o.get('type') in ('terrain','furniture'):
                    id=o.get('id');definitions.update([id] if isinstance(id,str) else id if isinstance(id,list) else [])
    maps={};stats=Counter()
    for record in manifest['floors']:
        pack=record['pack']
        if pack not in indices:indices[pack]=index(json.loads((ROOT/'data/mods'/pack/'mapgen.json').read_text(encoding='utf-8')))
        terrain,furn,geom,payload=snapshot(indices[pack],record)
        tag=(record['name'],record['seed'],record['z'])
        assert set(terrain.values())|set(furn.values())<=definitions,(tag,'unresolved terrain/furniture')
        assert geom==record['geometry_sha256'],(tag,'geometry changed, regenerate approved manifest')
        assert payload==record['payload_sha256'],(tag,'gameplay changed, regenerate approved manifest')
        maps[tag]=terrain;stats['floors']+=1;stats['chunks']+=len(record['points'])
    for (name,seed,z),terrain in maps.items():
        above=maps.get((name,seed,z+1))
        if above is None:continue
        up={q for q,t in terrain.items() if t=='t_stairs_up'}
        down={q for q,t in above.items() if t=='t_stairs_down'}
        assert up==down,(name,seed,z,'stairs mismatch')
        stats['aligned_stairs']+=len(up)
    core=ROOT/'data/mods/immersion_furniture_core'
    defs=json.loads((core/'architecture_e27_segments.json').read_text(encoding='utf-8'))
    tile=json.loads((core/'architecture_e27_tileset.json').read_text(encoding='utf-8'))[0]['tiles-new'][0]
    with (core/tile['file']).open('rb') as f:
        png=f.read(24)
    assert png[:8]==b'\x89PNG\r\n\x1a\n'
    w,h=struct.unpack('>II',png[16:24]);capacity=w//tile['sprite_width']*(h//tile['sprite_height'])
    assert {d['id'] for d in defs}=={d['id'] for d in tile['tiles']}
    assert all(0<=d['fg']<capacity for d in tile['tiles'])
    stats['sprite_segments']=len(defs)
    print('Architecture 3.0 regression:',dict(stats))
if __name__=='__main__':main()
