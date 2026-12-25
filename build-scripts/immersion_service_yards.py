"""Mark small coherent dockside/plant work zones, without touching roads or hulls."""
import json,collections,random
from compile_immersion_fitout import ROOT,selected_groups,stable,path_ok
from immersion_furnishing import *
from apply_immersion_architecture import encode
from benchmark_architecture import save
STATIONS=[('f_imm_machine_shop_workbench','f_imm_industrial_tool_board','f_imm_industrial_tool_cabinet'),
          ('f_imm_inspection_workstation','f_imm_mesh_office_chair','f_imm_hose_reel_station'),
          ('f_imm_welding_workbench','f_imm_twin_tank_compressor','f_imm_industrial_tool_board')]
def run(mod):
    path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());seen=set();stats=collections.Counter()
    for name,z,opts,_ in selected_groups(mod,es):
        if z!=0 or not any(w in name for w in ('shipyard','terminal','repair','auto','cargo')):continue
        for i,opt in enumerate(opts):
            objs={p:o for p,k,o in opt};T,F,_,protected,_=grid_load(objs);old=connectivity(T,F);BT=T.copy();BF=F.copy();rng=random.Random(stable('yard',mod,name,i));zones=0
            coords=list(objs);rng.shuffle(coords)
            for cx,cy in coords:
                o=objs[cx,cy]
                if id(o) in seen or o.get('place_vehicles') or o.get('place_npcs'):continue
                # Only the side of an existing building or working dock, not an
                # airport runway or arbitrary empty lot; leave two-tile access.
                candidates=[]
                for x in range(cx*24+2,cx*24+17):
                    for y in range(cy*24+2,cy*24+18):
                        area=rect(x,y,x+5,y+3);margin=rect(x-2,y-2,x+7,y+5)
                        if any(T.get(p)!='t_pavement' for p in area) or area&protected or any(p in F for p in area):continue
                        if not any('wall' in str(T.get(p)) or T.get(p)=='t_dock' for p in margin-area):continue
                        if any(p in protected for p in margin):continue
                        candidates.append((x,y,area))
                if not candidates:continue
                x,y,area=rng.choice(candidates)
                fixtures=STATIONS[zones%len(STATIONS)]
                if any(f not in DEFS for f in fixtures):continue
                for q,f in zip([(x+1,y+1),(x+2,y+1),(x+4,y+1)],fixtures):F[q]=f
                for q in area:
                    if q[1] in (y,y+3):T[q]='t_pavement_y'
                protected.update(rect(x-2,y-2,x+7,y+5));zones+=1
                if zones>=8:break
            if zones and path_ok(T,F,old):
                for (cx,cy),o in objs.items():
                    if id(o) in seen:continue
                    t,f=decode(o);nt={p:T[cx*24+p[0],cy*24+p[1]] for p in t};nf={p:F[cx*24+p[0],cy*24+p[1]] for p in t if (cx*24+p[0],cy*24+p[1]) in F}
                    if nt!=t or nf!=f:encode(nt,nf,24,24,o)
                stats['zones']+=zones
            seen.update(map(id,objs.values()))
    save(path,es);return dict(stats)
if __name__=='__main__':
    for mod in ('aquatic_expansion','megastructures'):print(mod,run(mod),flush=True)
