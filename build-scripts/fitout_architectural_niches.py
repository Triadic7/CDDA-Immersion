"""Conservative wider openings for repeat-shell small service buildings.
Only interior walls separating two existing functional rooms are considered;
scripted locations, fixed fixtures, door approaches, stairs and vehicle chunks
are never changed. Different variants open different room interfaces.
"""
import collections,json,random
from compile_immersion_fitout import ROOT,selected_groups,stable,path_ok
from immersion_furnishing import grid_load,indoor,pass_t,comps,neighbors,connectivity,transition
from refine_immersion_architecture import decode
from apply_immersion_architecture import encode
from benchmark_architecture import save
TARGETS={
 'forgotten_places':{'ec_fp_motel','ec_fp_weather','ec_fp_storage'},
 'renewable_industry':{'ec_ri_recycling_depot'},
 'survivor_camp_plus':{'ec_scp_abandoned_work_camp'},
 'underground_expansion':{'ec_ue_pump','ec_ue_service'},
 'urban_diversity':{'ec_ud_barber'}
}
def merge(mod,name,z,i,option):
    if i==0:return False
    objs={coord:o for coord,_,o in option};T,F,fixed,protected,vehicles=grid_load(objs)
    rooms=comps({p for p,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t and not transition(t)})
    labels={p:j for j,c in enumerate(rooms) if len(c)>=8 for p in c}
    blocked=fixed|protected|set(F)|vehicles
    choices=[]
    for (x,y),t in T.items():
        if t not in ('t_wall','t_wall_wood','t_concrete_wall','t_wall_metal'):continue
        for dx,dy in [(1,0),(0,1)]:
            line=[(x+j*dx,y+j*dy) for j in range(3)]
            if len({(p[0]//24,p[1]//24) for p in line})!=1:continue
            if any(T.get(p)!=t or p in blocked for p in line):continue
            a=[(p[0]-dy,p[1]-dx) for p in line];b=[(p[0]+dy,p[1]+dx) for p in line]
            if not all(p in labels for p in a+b):continue
            if len({labels[p] for p in a})!=1 or len({labels[p] for p in b})!=1 or labels[a[0]]==labels[b[0]]:continue
            if any(p in F for p in a+b):continue
            choices.append((line,a,b))
    rng=random.Random(stable(mod,name,z,i,'wide interface'));rng.shuffle(choices)
    old=connectivity(T,F)
    for line,a,b in choices:
        before={p:T[p] for p in line}
        for p,t in zip(line,a):T[p]=T[t]
        if path_ok(T,F,old):
            cx,cy=line[0][0]//24,line[0][1]//24;o=objs[cx,cy];t,f=decode(o)
            for x,y in line:t[x-cx*24,y-cy*24]=T[x,y]
            encode(t,f,24,24,o);return True
        T.update(before)
    return False
def run(mod,names):
    p=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(p.read_text(encoding='utf-8'));changed=[]
    for n,z,opts,_ in selected_groups(mod,es):
        if n not in names:continue
        for i,opt in enumerate(opts):
            if merge(mod,n,z,i,opt):changed.append((n,z,i))
    if changed:save(p,es)
    print(mod,changed,flush=True)
if __name__=='__main__':
    for m,n in TARGETS.items():run(m,n)
