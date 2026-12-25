"""Improve occupied sites without combat changes or rare vehicle obstruction."""
import json,collections
from compile_immersion_fitout import ROOT,selected_groups,path_ok
from immersion_furnishing import *
from immersion_vehicle_activity import existing_showcase_clearance
from apply_immersion_architecture import encode
from benchmark_architecture import save

def run(mod):
    path=ROOT/'data/mods'/mod/'mapgen.json';entries=json.loads(path.read_text());seen=set();counts=collections.Counter()
    for name,z,options,_ in selected_groups(mod,entries):
        if z!=0:continue
        for option in options:
            for coord,_,o in option:
                if id(o) in seen or not o.get('rows'):continue
                seen.add(id(o));T,F=decode(o);old=connectivity(T,F)
                _,_,_,protected,_=grid_load({(0,0):{k:v for k,v in o.items() if k not in ('place_vehicles','furniture')}})
                if o.get('place_vehicles'):
                    if mod!='vehicle_engineering_expanded':continue
                    protected|=existing_showcase_clearance(o)
                FF=dict(F)
                # Adjacent to existing fixtures, not scattered across the yard.
                anchors=sorted(p for p,f in F.items() if any(w in f for w in ('workbench','workstation','tool_board','tool_cabinet','bench','counter')))
                if not anchors:anchors=sorted(F)
                for p in anchors:
                    if p in protected:continue
                    for q in neighbors(p):
                        if q not in T or q in FF or q in protected or not (1<=q[0]<=22 and 1<=q[1]<=22):continue
                        if not pass_t(T[q]) or transition(T[q]) or 'door' in T[q]:continue
                        if T[q] not in ('t_grass','t_pavement','t_pavement_y','t_dirt') and not indoor(T[q]):continue
                        f='f_imm_machine_shop_workbench' if mod=='vehicle_engineering_expanded' else 'f_imm_guard_station_bench'
                        if f not in DEFS or f in F.values():f='f_imm_mesh_office_chair'
                        if f in F.values():continue
                        if not path_ok(T,FF|{q:f},old):continue
                        FF[q]=f;counts['furniture']+=1
                        o.setdefault('place_graffiti',[]).append({'x':q[0],'y':q[1],'text':'SERVICE CHECK-IN — KEEP ACCESS CLEAR' if mod=='vehicle_engineering_expanded' else 'SUPPLY CHECK-IN — KEEP THE WALKWAY CLEAR'})
                        counts['signage']+=1;break
                    if FF!=F:break
                if FF!=F:encode(T,FF,24,24,o)
    save(path,entries);return dict(counts)
if __name__=='__main__':
    for mod in ('specialist_survivors','survivor_camp_plus','vehicle_engineering_expanded'):print(mod,run(mod),flush=True)
