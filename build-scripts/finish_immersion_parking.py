"""Finalize inherited-footprint clearance and ground-level parking/assembly sites."""
import json,sys
from compile_immersion_fitout import ROOT,MODS,selected_groups,stable
from immersion_vehicle_activity import plan,swept,allowed_surface,MODELS
from immersion_furnishing import grid_load,decode
from benchmark_architecture import save
from validate_immersion_density import previous
def finish(base):
    for mod in MODS:
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());old=previous(mod,base)
        for a,b in zip(old,es):
            oa=a.get('object',{});ob=b.get('object',{});n=len(oa.get('place_vehicles',[]))
            if len(ob.get('place_vehicles',[]))<=n:continue
            T,F=decode(ob);_,_,_,p,_=grid_load({(0,0):oa})
            for r in ob['place_vehicles'][n:]:
                model=r['vehicle'];pos=r['x'],r['y'];name=str(a.get('om_terrain',''))
                valid=lambda m:all(T.get(q) in allowed_surface(m,name) and q not in F and q not in p for q in swept(pos,m))
                if not valid(model):
                    if valid('car_mini'):r.update(vehicle='car_mini',chance=MODELS['car_mini'][1])
                    else:ob['place_vehicles'].remove(r)
            if not ob.get('place_vehicles') and 'place_vehicles' not in oa:ob.pop('place_vehicles',None)
        if mod in ('megastructures','vertical_cataclysm'):
            seen=set()
            for name,z,opts,_ in selected_groups(mod,es):
                if z!=0:continue
                for i,opt in enumerate(opts):
                    objs={p:o for p,k,o in opt};T,F,_,protected,_=grid_load(objs)
                    for (cx,cy),o in objs.items():
                        if id(o) in seen:protected.update((cx*24+x,cy*24+y) for x in range(24) for y in range(24))
                    for coord,a,_ in plan(mod,name,z,T,F,protected,objs,stable('parking-final',mod,name,z,i)):
                        objs[coord].setdefault('place_vehicles',[]).append(a)
                    seen.update(map(id,objs.values()))
        save(path,es)
if __name__=='__main__':finish(sys.argv[1])
