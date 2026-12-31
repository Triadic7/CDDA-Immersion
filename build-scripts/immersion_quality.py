"""Whole-floor quality pass for explicit mapgen, preserving scripted placements.

Run one stage at a time. The room checker distinguishes closets from bedrooms,
and considers fixture evidence before stale architectural annotations.
"""
import argparse, copy, json
from collections import Counter
from pathlib import Path
from compile_immersion_fitout import ROOT, MODS, selected_groups, stable, explicit_roles, profile_for, path_ok
from immersion_furnishing import *
from immersion_complete_rooms import room_cells, carve, FIXTURES, DIM
from immersion_density import role_for, CLUTTER, SURFACE
from apply_immersion_architecture import encode, prop
from benchmark_architecture import save

BEDS={'f_bed','f_bunkbed','f_makeshift_bed',*(fid(f) for f in ('oak_framed_bed','upholstered_bed','low_platform_bed','luxury_panel_bed','steel_bunk_bed','makeshift_sleeping_cot'))}
STAGES=('integrity','essential','materials','relationships','detail','identity')
FLOORS={'t_floor','t_floor_blue','t_floor_green','t_floor_red','t_floor_waxed','t_floor_waxed_y','t_linoleum_gray','t_linoleum_white','t_thconc_floor','t_strconc_floor','t_metal_floor','t_marble_floor','t_floor_resin',*(f't_carpet_wood_{c}' for c in ('green','purple','red','yellow')),*(f't_carpet_concrete_{c}' for c in ('green','purple','red','yellow'))}
def wall(t):
    return isinstance(t,str) and any(s in t for s in ('wall','window','door','glass','t_card_','bars'))
def jamb(T,p):
    x,y=p
    return any(wall(T.get((x-dx,y-dy))) and wall(T.get((x+dx,y+dy))) for dx,dy in ((1,0),(0,1)))
def flags(T):
    return {p for p,t in T.items() if 'door' in t and 'frame' not in t and not jamb(T,p)}, {p for p,t in T.items() if 'wall' in t and not any(wall(T.get(q)) for q in neighbors(p))}
def fixture_role(room,F,roles,profile):
    items=[F[p] for p in room if p in F]
    if any('toilet' in f for f in items):return 'washroom'
    if any('range' in f or 'stove' in f for f in items) and any('refrigerator' in f or 'kitchen_sink' in f for f in items):
        if len(room)>=40 and (any('sofa' in f or 'sectional' in f or 'loveseat' in f for f in items) or sum(roles.get(p)=='living' for p in room)>len(room)/2):return 'living'
        return 'kitchen'
    if any(f in BEDS for f in items):return 'bedroom'
    if len(room)<16 and any('wardrobe' in f or 'dresser' in f for f in items):return 'closet'
    tagged=Counter(roles.get(p) for p in room)
    semantic=tagged.most_common(1)[0][0] if tagged else None
    if any('hospital_bed' in f or 'intensive_care_bed' in f or 'examination_' in f for f in items):return 'clinic'
    inferred=role_for(profile,room,F,roles)
    if inferred=='bedroom' and semantic!='bedroom':
        if profile in ('residential','shelter','camp') and any('wardrobe' in f or 'nightstand' in f for f in items):return 'bedroom'
        return 'clinic' if profile=='blacksite' else 'living' if profile in ('residential','shelter','camp') else 'office'
    if inferred=='washroom' and semantic!='washroom' and not any('shower' in f or 'bathtub' in f for f in items):return 'lab' if profile=='blacksite' else 'office'
    if inferred=='kitchen' and semantic!='kitchen' and not any('range' in f or 'stove' in f or 'kitchen_sink' in f for f in items):return 'lab' if profile=='blacksite' else 'mess'
    return inferred
def wallside(p,room,T):
    return any(n not in room and wall(T.get(n)) for n in neighbors(p))
def reachable(room,occ,new):
    return no_new_disconnect(room,new,occ) and bool(room-set(new))
def put_group(room,T,F,protected,pattern,prefer=None):
    """Try every orientation; never put furniture on an existing fixture or aisle."""
    old={p:F[p] for p in room if p in F}
    for g in pattern:
        for j,d in enumerate(candidates(g,room,old,protected,random.Random(123),room)):
            if j>=100:break
            if reachable(room,old,old|d):
                F.update(d);return len(d)
    return 0
def add_essential(room,T,F,protected,role,style):
    items={F[p] for p in room if p in F};added=0
    if role=='bedroom' and len(room)>=16:
        if not items&BEDS:
            bed=['oak_framed_bed','upholstered_bed','low_platform_bed','luxury_panel_bed'][style%4]
            patterns=[G('bed and nightstands',['NBN'],{'N':'compact_nightstand','B':bed},(.25,.15),True),
                      G('bed and nightstand',['BN'],{'B':bed,'N':'compact_nightstand'},(.25,.15),True),
                      G('bed',['B'],{'B':bed},(.25,.15),True)]
            added+=put_group(room,T,F,protected,patterns)
        if not any('wardrobe' in f or 'dresser' in f for f in items):
            added+=put_group(room,T,F,protected,[G('wardrobe',['W'],{'W':'bedroom_wardrobe'},(.85,.15),True)])
    if role in ('washroom','kitchen'):
        required=[('toilet','compact_toilet'),('basin','wall_mounted_basin'),('shower','corner_shower')] if role=='washroom' else [('refrigerator','cream_refrigerator'),('range','electric_range'),('kitchen_sink','porcelain_kitchen_sink'),('counter','stone_kitchen_counter')]
        for key,f in required:
            if key=='shower' and any('bathtub' in v for v in items):continue
            if not any(key in v for v in items):
                added+=put_group(room,T,F,protected,[G('essential '+key,['X'],{'X':f},(.15,.15),True)])
    return added
def material(role,profile,style):
    if role=='bedroom':return ['t_carpet_wood_green','t_floor_waxed','t_floor','t_carpet_wood_green'][style%4]
    if role=='washroom':return 't_linoleum_white'
    if role=='kitchen':return ['t_linoleum_gray','t_linoleum_white'][style%2]
    if role in ('lab','clinic'):return ['t_linoleum_white','t_linoleum_gray'][style%2]
    if role in ('containment','electrical','utility'):return 't_thconc_floor'
    if role in ('assembly','workshop','engine','rigging','welding'):return ['t_thconc_floor','t_strconc_floor'][style%2]
    if role in ('office','meeting'):return ['t_carpet_concrete_green','t_floor_waxed','t_floor'][style%3]
    if role=='living':return ['t_floor','t_floor_waxed','t_floor'][style%3]
    if role in ('stores','pantry','closet'):return 't_floor' if profile=='residential' else 't_thconc_floor'
    if role=='mess':return 't_floor_waxed' if profile=='residential' else 't_linoleum_gray'
    return None
def relationship(room,T,F,protected,role,style,profile):
    """Connect existing anchors with companions; no extra rare fixtures."""
    if role not in ROLE_CAPS or len(room)<12:return 0
    before={p:F[p] for p in room if p in F};target=int(len(room)*min(.53,ROLE_CAPS[role]+.08))
    if len(before)>=target:return 0
    pairs=[(('bed','bunk'),('compact_nightstand',),2), (('desk','workstation','monitoring_console'),('mesh_office_chair',),1),
           (('coffee_table',),('linen_armchair',),2), (('dining_table','meeting_table','f_table'),('visitor_chair',),3),
           (('range','kitchen_sink','refrigerator'),('stone_kitchen_counter',),1),
           (('workbench',),('industrial_tool_board',),1)]
    occ=dict(before);cnt=Counter(occ.values())
    for p,f in sorted(before.items()):
        for keys,companions,limit in pairs:
            if not any(k in f for k in keys) or ('bedroom_wardrobe' in f):continue
            for s in companions:
                item=fid(s)
                if cnt[item]>=REPEAT.get(s,1) or sum(occ.get(q)==item for q in neighbors(p))>=limit:continue
                nbs=[q for q in neighbors(p) if q in room and q not in occ and q not in protected]
                if 'desk' in f or 'workstation' in f: nbs.sort(key=lambda q:wallside(q,room,T))
                else:nbs.sort(key=lambda q:not wallside(q,room,T))
                for q in nbs:
                    if len(occ)>=target:break
                    if reachable(room,occ,occ|{q:item}):
                        occ[q]=item;cnt[item]+=1;break
    F.update(occ)
    # Two or three complete purposeful groups, not random fill.
    options=groups(role,style,len(room)>180)
    for g in options:
        if len({p for p in room if p in F})>=target:break
        occ={p:F[p] for p in room if p in F};cnt=Counter(occ.values())
        for j,d in enumerate(candidates(g,room,occ,protected,random.Random(style),room)):
            if j>=28:break
            delta=Counter(d.values())
            if len(d)<2 or len(occ)+len(d)>target:break
            if any(categories(f) or short(f) in FLOOR_CAPS or cnt[f]+v>REPEAT.get(short(f),1) for f,v in delta.items()):break
            if reachable(room,occ,occ|d):
                F.update(d);break
    return sum(p in F for p in room)-len(before)
def safe_option(mod,name,z,i,objs,seen,stage):
    if any(len(o.get('rows',[]))!=24 or any(len(r)!=24 for r in o['rows']) or o.keys()&{'palettes','mapping','rotation','place_nested'} for o in objs.values()):return Counter(unsupported=1)
    T,F,fixed,protected,vehicles=grid_load(objs)
    if any(not isinstance(v,str) or v not in DEFS for v in list(T.values())+list(F.values())):return Counter(unsupported=1)
    for (cx,cy),o in objs.items():
        if id(o) in seen or o.get('place_npcs') or o.get('faction_owner'):protected.update(rect(cx*24,cy*24,cx*24+23,cy*24+23))
    protected.update(p for p in T if any(n not in T for n in neighbors(p)))
    BT,BF=T.copy(),F.copy();old=connectivity(T,F);stats=Counter(); profile=profile_for(mod,name,z)
    roles,_=explicit_roles(mod,name,z,i);rng=random.Random(stable('quality',mod,name,z,i))
    rooms=room_cells(T);rolemap={min(r):fixture_role(r,F,roles,profile) for r in rooms}
    if stage=='integrity':
        d,w=flags(T);stats.update(door_flags=len(d),isolated_wall_flags=len(w))
        # Only close a one-tile gap between structural tiles if this does not
        # affect a scripted location, building entrance, or reachable component.
        for p in sorted(w):
            for q in neighbors(p):
                if q in protected or q in F or T.get(q) not in FLOORS:continue
                dx,dy=q[0]-p[0],q[1]-p[1];r=(q[0]+dx,q[1]+dy)
                if not wall(T.get(r)) or not any(wall(T.get(n)) for n in neighbors(r) if n!=q):continue
                v=T[q];T[q]=T[p]
                if path_ok(T,F,old) and len(flags(T)[1])<len(w):stats['joined_wall']+=1;w=flags(T)[1];break
                T[q]=v
    elif stage=='essential':
        # Houses and upper residential floors with no bed get a real sleeping
        # room. Never turn the tower lobby, parking floor, or corridor into one.
        house=mod in ('modern_homes','better_interiors','urban_diversity') and profile=='residential' and z>=0
        if house and not any(f in BEDS for f in F.values()) and not any(v=='bedroom' for v in rolemap.values()):
            suitable=[r for r in rooms if len(r)>=20 and rolemap[min(r)] in ('living','office',None) and any(p in F for p in r)]
            if suitable:
                room=min(suitable,key=lambda r:(abs(len(r)-40),min(r)))
                # For larger open plans carve an enclosed sleeping room.
                if len(room)>=65:
                    FIXTURES['sleep']=('f_imm_oak_framed_bed','f_imm_compact_nightstand','f_imm_bedroom_wardrobe');DIM['sleep']=(6,5)
                    result=carve(T,F,room,protected,'sleep',rng)
                    if result:stats['bedrooms_carved']+=1;rooms=room_cells(T);rolemap={min(r):fixture_role(r,F,roles,profile) for r in rooms}
                    else:rolemap[min(room)]='bedroom'
                else:rolemap[min(room)]='bedroom'
        for r in rooms:
            role=rolemap[min(r)]
            if role not in ('bedroom','washroom','kitchen'):continue
            if role=='bedroom' and len(r)<16:continue
            count=add_essential(r,T,F,protected,role,rng.randrange(100));stats['essential_furniture']+=count
            if role=='bedroom':
                stats['bedrooms']+=1
                if not any(F.get(p) in BEDS for p in r):stats['missing_beds']+=1
    elif stage=='materials':
        for r in rooms:
            role=rolemap[min(r)];target=material(role,profile,rng.randrange(100))
            if not target or len(r)<8 or target not in DEFS:continue
            # Keep existing light sources; do not turn locked or scripted tiles
            # into floor. Material-only changes may cover scripted floor tiles
            # only if move cost and indoor semantics stay identical.
            for p in r:
                if T[p] not in FLOORS or T[p]==target:continue
                o=objs[p[0]//24,p[1]//24]
                if id(o) in seen or o.get('place_npcs') or o.get('faction_owner') or o.get('place_vehicles'):continue
                if not {'INDOORS','SUPPORTS_ROOF','COLLAPSES'}<=set(prop(T[p],'flags',[])) or not {'INDOORS','SUPPORTS_ROOF','COLLAPSES'}<=set(prop(target,'flags',[])):continue
                if prop(T[p],'move_cost')!=prop(target,'move_cost'):continue
                T[p]=target;stats['floor_tiles']+=1
    elif stage=='relationships':
        for r in rooms:
            stats['related_furniture']+=relationship(r,T,F,protected,rolemap[min(r)],rng.randrange(100),profile)
    elif stage=='detail':
        for r in rooms:
            role=rolemap[min(r)]
            choices=CLUTTER.get(role)
            if not choices or len(r)<12:continue
            surfaces=[p for p in sorted(r) if p not in protected and p in F and any(s in F[p] for s in SURFACE)]
            rng.shuffle(surfaces)
            for p in surfaces[:min(2,max(1,len(r)//60))]:
                o=objs[p[0]//24,p[1]//24]
                o.setdefault('place_item',[]).append({'item':rng.choice(choices),'x':p[0]%24,'y':p[1]%24,'chance':25,'amount':1})
                stats['clutter']+=1
    elif stage=='identity':
        # Purpose-specific zones for facilities that already have a defined
        # industrial/lab room, rather than uniform decoration everywhere.
        for r in rooms:
            role=rolemap[min(r)]
            if len(r)<70 or role not in ('assembly','lab','containment','engine','rigging','workshop'):continue
            g={'assembly':('inspection_workstation','mesh_office_chair'),'lab':('white_workstation_desk','mesh_office_chair'),'containment':('research_monitoring_console','mesh_office_chair'),'engine':('machine_shop_workbench','industrial_tool_board'),'rigging':('welding_workbench','hose_reel_station'),'workshop':('machine_shop_workbench','industrial_tool_board')}[role]
            if sum(F.get(p)==fid(g[0]) for p in r)>=2:continue
            stats['specialized_station']+=put_group(r,T,F,protected,[G('purpose station',['AB'],{'A':g[0],'B':g[1]},(.8,.8),True)])
    if not path_ok(T,F,old) or any((stage!='materials' and T[p]!=BT[p]) or F.get(p)!=BF.get(p) for p in fixed):
        return Counter(rejected=1)
    for (cx,cy),o in objs.items():
        if id(o) in seen:continue
        t,f=decode(o);nt={p:T[cx*24+p[0],cy*24+p[1]] for p in t};nf={p:F[cx*24+p[0],cy*24+p[1]] for p in t if (cx*24+p[0],cy*24+p[1]) in F}
        if nt!=t or nf!=f:encode(nt,nf,24,24,o)
    return stats
def run(mod,es,stage,benchmark=False):
    seen=set();stats=Counter()
    for name,z,opts,_ in selected_groups(mod,es):
        if benchmark and (mod,name,z) not in [('vertical_cataclysm','ec_vc_residential_v2',4),('lost_prototypes','ec_lp_blacksite',-1)]:continue
        for i,opt in enumerate(opts):
            if not opt or (benchmark and i):continue
            objs={p:o for p,k,o in opt}
            stats.update(safe_option(mod,name,z,i,objs,seen,stage));seen.update(map(id,objs.values()))
    return dict(stats)
def main():
    p=argparse.ArgumentParser();p.add_argument('--stage',choices=STAGES,required=True);p.add_argument('--mods',nargs='+',choices=MODS,default=MODS);p.add_argument('--benchmark',action='store_true');p.add_argument('--report',type=Path,required=True);a=p.parse_args();report={}
    for mod in a.mods:
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());old=copy.deepcopy(es)
        report[mod]=run(mod,es,a.stage,a.benchmark)
        if es!=old and not a.benchmark:save(path,es)
        print(mod,report[mod],flush=True)
    a.report.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
