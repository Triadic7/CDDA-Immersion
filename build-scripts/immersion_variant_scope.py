"""Lock compatible weighted multi-OMT layouts to one overmap-special parameter.

Uses the same JSON switch/default convention as the established Blacksite
benchmark. Only complete explicit row maps with identical weight distributions
are eligible; no recipe updates, single-tile alternatives or mismatched options.
"""
import argparse,collections,copy,json,re
from pathlib import Path
from benchmark_architecture import save
from apply_immersion_architecture import ROOT,MODS,encode
from refine_immersion_architecture import decode
def specials(mod):
    for fn in ('overmap_special.json','city_buildings.json'):
        p=ROOT/'data/mods'/mod/fn
        if p.exists():
            yield from json.loads(p.read_text(encoding='utf-8'))
def key(overmap):return re.sub(r'_(north|south|east|west)$','',overmap)
def scoped_groups(mod,entries):
    direct=collections.defaultdict(list);nested={}
    for e in entries:
        if isinstance(e.get('om_terrain'),str):direct[e['om_terrain']].append(e)
        if isinstance(e.get('nested_mapgen_id'),str):nested[e['nested_mapgen_id']]=e['object']
    for s in specials(mod):
        floors=collections.defaultdict(list);param=None;choices=None
        for a in s.get('overmaps',[]):
            if 'overmap' not in a:continue
            k=key(a['overmap']);es=direct.get(k,[])
            if not es:continue
            x,y,z=a['point'];o=es[0]['object'];params=o.get('parameters',{})
            candidate=next((p for p in params if p.startswith('imm_arch_scope_')),None)
            if candidate:
                param=candidate;choices=[t[0] for t in params[param]['default']['distribution']]
            floors[z].append(((x,y),k,es))
        if not param:continue
        for z,rows in sorted(floors.items()):
            options=[]
            for choice in choices:
                option=[]
                for coord,k,es in rows:
                    o=es[0]['object']
                    if param in o.get('parameters',{}):
                        a=o['place_nested'][0]['chunks'][0];o=nested[a['cases'][choice]]
                    elif len(es)!=1 or not o.get('rows'):continue
                    option.append((coord,k,o))
                if option:options.append(option)
            if options:yield s['id'],z,options,None
def synchronize(mod):
    p=ROOT/'data/mods'/mod/'mapgen.json';entries=json.loads(p.read_text(encoding='utf-8'));lookup=collections.defaultdict(list)
    for e in entries:
        if isinstance(e.get('om_terrain'),str):lookup[e['om_terrain']].append(e)
    replace={};reports=[]
    for s in specials(mod):
        keys=list(dict.fromkeys(key(a['overmap']) for a in s.get('overmaps',[]) if 'overmap' in a and key(a['overmap']) in lookup))
        if len(keys)<2 or any(k in replace for k in keys):continue
        weighted=[k for k in keys if len(lookup[k])>1]
        if len(weighted)<2:continue
        weights={tuple(e.get('weight',1000) for e in lookup[k]) for k in weighted}
        if len(weights)!=1:continue
        w=next(iter(weights))
        if len(w) not in (3,4) or any(n<=0 for n in w):continue
        if any(any(not e['object'].get('rows') or len(e['object']['rows'])!=24 or any(len(r)!=24 for r in e['object']['rows']) or e['object'].keys()&{'palettes','mapping','place_nested','parameters','rotation','faction_owner'} or not set(e)<= {'type','om_terrain','method','weight','object'} for e in lookup[k]) for k in weighted):continue
        param='imm_arch_scope_'+re.sub(r'[^a-z0-9_]','_',s['id'].lower())
        choices=[f'plan_{i+1}' for i in range(len(w))]
        spec={'type':'string','scope':'overmap_special','default':{'distribution':[[c,n] for c,n in zip(choices,w)]}}
        for k in weighted:
            ids={c:f'{k}_imm_arch_{c}' for c in choices}
            wrapper={'type':'mapgen','method':'json','om_terrain':k,'object':{'fill_ter':lookup[k][0]['object'].get('fill_ter','t_floor'),'parameters':{param:spec},'place_nested':[{'x':0,'y':0,'chunks':[{'switch':{'param':param,'fallback':choices[0]},'cases':ids,'default':ids[choices[0]]}]}]}}
            out=[wrapper]
            for choice,e in zip(choices,lookup[k]):
                obj=copy.deepcopy(e['object']);t,f=decode(obj)
                if any(not isinstance(v,str) for v in list(t.values())+list(f.values())):raise ValueError((mod,k,'complex symbols'))
                encode(t,f,24,24,obj);obj.pop('fill_ter',None);obj['mapgensize']=[24,24]
                out.append({'type':'mapgen','method':'json','nested_mapgen_id':ids[choice],'object':obj})
            replace[k]=out
        reports.append({'special':s['id'],'options':len(w),'locked_chunks':len(weighted)})
    output=[];seen=set()
    for e in entries:
        k=e.get('om_terrain')
        if not isinstance(k,str) or k not in replace:output.append(e);continue
        if k not in seen:output.extend(replace[k]);seen.add(k)
    if replace:save(p,output)
    return reports
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('mods',nargs='+',choices=MODS);a=p.parse_args()
    for m in a.mods:print(m,json.dumps(synchronize(m)),flush=True)
