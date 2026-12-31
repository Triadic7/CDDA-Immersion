#!/usr/bin/env python3
"""Fit out small outdoor sites without changing faction base or vehicle mechanics."""
import copy,json
from whole_building_architecture import ROOT, decode, encode, save, rect, DEFS
def camp():
    path=ROOT/'data/mods/survivor_camp_plus/mapgen.json'
    es=json.loads(path.read_text())
    variants=[e for e in es if e.get('om_terrain')=='ec_scp_abandoned_work_camp']
    for i,e in enumerate(variants):
        o=e['object'];T,F=decode(o)
        # Roof-supported cabins: keep their five-by-five exterior footprints.
        # A bunk cabin and washroom/work cabin on either side of the camp road.
        rooms=[{(x,y) for x in range(4,7) for y in range(9,14) if T[x,y]=='t_dirtfloor'},
               {(x,y) for x in range(17,20) for y in range(9,14) if T[x,y]=='t_dirtfloor'}]
        sets=[['f_imm_steel_bunk_bed','f_imm_wooden_dresser','f_imm_compact_nightstand'],
              ['f_imm_industrial_wash_sink','f_imm_salvaged_workshop_bench','f_imm_industrial_tool_cabinet']]
        for n,room in enumerate(rooms):
            for p in room:F.pop(p,None)
            for p,f in zip(sorted(room,key=lambda p:(p[0] if i!=1 else -p[0],p[1])),sets[n]):F[p]=f
        # Outdoor shared space away from the road and existing hut entrances.
        for p,f in [((8,16),'f_imm_picnic_table'),((8,17),'f_imm_wooden_outdoor_bench'),((15,16),'f_imm_garden_supply_rack')]:
            if f in DEFS and T[p] in {'t_grass','t_dirt'}:F[p]=f
        encode(T,F,24,24,o)
    save(path,es)
def vehicles():
    path=ROOT/'data/mods/vehicle_engineering_expanded/mapgen.json';es=json.loads(path.read_text());out=[]
    for e in es:
        o=e['object']
        if not o.get('rows'):out.append(e);continue # offshore vehicle-only encounter
        weight=e.get('weight',1000)
        for i in range(3):
            v=copy.deepcopy(e);v['weight']=weight//3+(i<weight%3)
            ob=v['object'];T,F=decode(ob)
            # Service islands at edges, outside the vehicle's extents plus a
            # two-tile margin (all three vehicles are centered at 12,12).
            for p in list(F):F.pop(p)
            positions=[[(18,4),(19,4),(20,4),(20,5),(19,7)],[(17,19),(18,19),(19,19),(20,19),(20,17)],[(18,5),(18,6),(18,7),(21,5),(21,6)]][i]
            fs=['f_imm_salvaged_workshop_bench','f_imm_industrial_tool_cabinet','f_imm_hose_reel_station','f_imm_industrial_wash_sink','f_imm_guard_station_bench']
            for p,f in zip(positions,fs):
                if f in DEFS:F[p]=f
            # Make a paved pedestrian service pad, not a second parking lot.
            for x,y in positions:
                for p in rect(x-1,y-1,x+1,y+1):
                    if p in T and T[p]=='t_pavement_y':T[p]='t_pavement'
            encode(T,F,24,24,ob);out.append(v)
    save(path,out)
if __name__=='__main__':camp();vehicles()
