"""Curated outdoor service arrays for camp and vehicle-only spawn sites.
Reserve the entire conservative swept vehicle square in all cardinal rotations.
Do not touch construction stages, water-only sites or scripted loot/encounters.
"""
import collections,json
from immersion_furnishing import HERE as ROOT,DEFS,rect,neighbors,pass_t,pass_f,connectivity,ranges
from apply_immersion_architecture import encode
from refine_immersion_architecture import decode
from benchmark_architecture import save
def reserved(o):
    result=set()
    for k,records in o.items():
        if not k.startswith('place_') or not isinstance(records,list):continue
        for a in records:
            if isinstance(a,dict) and 'x'in a and 'y'in a:result.update((x,y) for x in ranges(a['x']) for y in ranges(a['y']))
    return result
def swept(o,protos):
    result=set()
    for a in o.get('place_vehicles',[]):
        if a.get('vehicle') not in protos:return rect(0,0,23,23)
        # Conservative radius for all orientations plus two-tile vehicle clearance.
        rad=max(max(abs(p['x']),abs(p['y'])) for p in protos[a['vehicle']]['parts'])+2
        for x in ranges(a['x']):
            for y in ranges(a['y']):result.update(rect(x-rad,y-rad,x+rad,y+rad))
    return result
def apply(mod):
    path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text(encoding='utf-8'))
    protos={};vp=path.parent/'vehicles.json'
    if vp.exists():protos={v['id']:v for v in json.loads(vp.read_text(encoding='utf-8')) if v.get('id') and v.get('parts')}
    counts=collections.Counter();index=collections.Counter()
    for e in es:
        k=e.get('om_terrain');o=e.get('object',{})
        if not isinstance(k,str) or not o.get('rows') or 'roof' in k:continue
        if mod=='survivor_camp_plus' and k!='ec_scp_abandoned_work_camp':continue
        t,f=decode(o);original=f.copy();blocked=reserved(o)|swept(o,protos)
        blocked.update(p for p,v in t.items() if 'door' in v or 'stairs' in v)
        blocked.update(n for p,v in t.items() if 'door' in v for n in neighbors(p))
        # Outfit an outdoor workspace along the service edge; don't force a group
        # if insufficient safe contiguous ground remains.
        i=index[k];index[k]+=1
        if mod=='survivor_camp_plus':
            names=['f_imm_picnic_table','f_imm_improvised_seating_bench','f_imm_garden_planter_box']
            valid={p for p,v in t.items() if v in ('t_dirt','t_grass') and p not in blocked and p not in f}
        else:
            names=['f_imm_inspection_workstation','f_imm_industrial_tool_board','f_imm_guard_station_bench']
            valid={p for p,v in t.items() if v in ('t_pavement','t_grass','t_dirt') and p not in blocked and p not in f}
        if mod=='vehicle_engineering_expanded':
            # A new furnishing outside the full swept area is permissible;
            # no movement of any prior furniture or terrain.
            names=[n for n in names if n not in f.values()]
        if not names:continue
        prefs=[(3,3),(20,3),(3,20)]
        tx,ty=prefs[i%3];plans=[]
        for x,y in valid:
            for dx,dy in [(1,0),(0,1)]:
                pts=[(x+j*dx,y+j*dy) for j in range(len(names))]
                if all(p in valid for p in pts):plans.append((abs(x-tx)+abs(y-ty),pts))
        if not plans:continue
        pts=min(plans)[1]
        for p,n in zip(pts,names):assert n in DEFS;f[p]=n
        assert len(connectivity(t,f))<=len(connectivity(t,original))
        encode(t,f,24,24,o);counts[k]+=1
    if counts:save(path,es)
    print(mod,dict(counts),flush=True)
if __name__=='__main__':
    for m in ('survivor_camp_plus','vehicle_engineering_expanded'):apply(m)
