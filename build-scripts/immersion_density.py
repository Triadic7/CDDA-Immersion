"""Additive room activity clusters and modest, contextual common clutter."""
from immersion_furnishing import *
from immersion_vehicle_activity import plan,existing_showcase_clearance
from compile_immersion_fitout import stable,profile_for,explicit_roles,path_ok
from apply_immersion_architecture import encode
TARGET={k:min(.58,v+.12) for k,v in ROLE_CAPS.items()}
TARGET.update(assembly=.37,engine=.39,rigging=.37,electrical=.35,workshop=.44,welding=.43,stores=.36)
# Compact arrangements fit beside already established functional groups.
PAIR={
 'living':[('reading nook','LS','modern_standing_lamp','linen_armchair'),('conversation nook','ST','leather_club_chair','side_table')],
 'bedroom':[('dressing space','DM','wooden_dresser','large_framed_mirror'),('bedside reading','LS','modern_standing_lamp','leather_club_chair')],
 'office':[('desk and seat','DS','compact_computer_desk','mesh_office_chair'),('visitor nook','ST','visitor_chair','side_table')],
 'meeting':[('breakout table','TS','round_meeting_table','visitor_chair'),('records station','DS','compact_computer_desk','mesh_office_chair')],
 'mess':[('small dining table','TS','f_table','visitor_chair'),('serving counter','CC','steel_kitchen_counter','steel_kitchen_counter')],
 'kitchen':[('preparation counter','CC','stone_kitchen_counter','stone_kitchen_counter'),('breakfast seating','TS','round_meeting_table','visitor_chair')],
 'washroom':[('wash area','WM','wall_mounted_basin','vanity_mirror')],
 'lab':[('documentation station','DS','white_workstation_desk','mesh_office_chair'),('sample bench','CC','resin_lab_counter','resin_lab_counter')],
 'containment':[('monitoring post','MS','research_monitoring_console','mesh_office_chair'),('preparation bench','CC','stainless_lab_counter','stainless_lab_counter')],
 'clinic':[('chart station','DS','white_workstation_desk','mesh_office_chair'),('patient side station','BT','examination_couch','side_table')],
 'security':[('watch station','DS','security_monitoring_station','mesh_office_chair')],
 'assembly':[('inspection bay','WS','inspection_workstation','mesh_office_chair'),('tool station','WB','assembly_workbench','industrial_tool_board')],
 'workshop':[('repair station','WB','machine_shop_workbench','industrial_tool_board'),('service station','WS','machine_shop_workbench','mesh_office_chair')],
 'welding':[('welding station','WB','welding_workbench','industrial_tool_board')],
 'engine':[('maintenance station','WB','machine_shop_workbench','industrial_tool_board')],
 'rigging':[('rigging station','WB','machine_shop_workbench','hose_reel_station')],
 'electrical':[('maintenance station','WB','machine_shop_workbench','industrial_tool_board')],
 'stores':[('inventory station','WS','machine_shop_workbench','mesh_office_chair')],
 'pantry':[('preparation counter','CC','steel_kitchen_counter','steel_kitchen_counter')],
 'retail':[('display and counter','DC','low_product_display_stand','convenience_checkout')],
 'recreation':[('rest nook','ST','compact_loveseat','side_table')]
}
CLUTTER={
 'living':('paper','ceramic_mug','wrapper'),'bedroom':('paper','pencil','towel'),
 'office':('paper','pencil','ceramic_mug'),'meeting':('paper','pencil','ceramic_mug'),
 'mess':('ceramic_mug','wrapper','bottle_plastic'),'kitchen':('dish_towel','ceramic_mug','wrapper'),
 'washroom':('soap','towel'),'clinic':('paper','towel','bottle_plastic'),
 'lab':('paper','pencil','bottle_plastic'),'containment':('paper','pencil'),
 'security':('paper','pencil','bottle_plastic'),'stores':('paper','wrapper'),
 'pantry':('wrapper','bottle_plastic'),'retail':('paper','wrapper','bottle_plastic'),
 'recreation':('wrapper','bottle_plastic','ceramic_mug')}
for role in ('assembly','workshop','engine','welding','rigging','electrical'):
    CLUTTER[role]=('paper','pencil','bottle_plastic')
SURFACE=('desk','counter','table','workbench','nightstand','dresser','workstation','f_rack','shelf')
def role_for(profile,room,F,roles):
    tagged=collections.Counter(roles[p] for p in room if p in roles)
    return tagged.most_common(1)[0][0] if tagged else classify(profile,room,F)
def is_storage(f):return any(s in f for s in ('crate','locker','rack','shelf','filing_unit','equipment_cabinet','tool_cabinet'))
def ok_group(d,occ,room_count,floor_count,role,target):
    delta=collections.Counter(d.values())
    if len(occ)+len(d)>target:return False
    if any(categories(f) or short(f) in FLOOR_CAPS for f in delta):return False
    if any(room_count[f]+n>REPEAT.get(short(f),1) for f,n in delta.items()):return False
    if role not in ('stores','pantry') and any(is_storage(f) for f in delta):return False
    return True
def add_room(room,role,F,protected,rng,style,profile):
    if role not in TARGET or len(room)<9:return {},[]
    occ={p:F[p] for p in room if p in F}
    if not occ:return {},[]
    before=dict(occ);cnt=collections.Counter(occ.values());target=int(len(room)*TARGET[role])
    protected=protected|{p for p in room if p not in occ and sum(n in room for n in neighbors(p))<=1}
    x0,y0,x1,y1=bounds(room)
    zones=[room]
    if len(room)>180 and role in ('assembly','workshop','engine','rigging','welding','electrical','stores'):
        zones=[room&rect(x,y,min(x+10,x1),min(y+8,y1)) for x in range(x0,x1+1,14) for y in range(y0,y1+1,11)]
    labels=[]
    # First try compact clusters, then compatible existing larger arrangements.
    for zi,zone in enumerate(zones):
        if len(zone)<6:continue
        patterns=[G(n,[row],dict(zip(row,(a,b))),(.25 if (zi+style)%2 else .75,.8),True) for n,row,a,b in PAIR.get(role,[])]
        patterns+=groups(role,style+zi,len(room)>180)
        rng.shuffle(patterns)
        for g in patterns:
            for trial,d in enumerate(candidates(g,zone,occ,protected,rng,room)):
                if trial>=24:break
                if not ok_group(d,occ,cnt,{},role,target):break
                # Every new piece should belong to a cluster, not solitary scatter.
                if len(d)<2:break
                if not no_new_disconnect(room,occ|d,before):continue
                occ.update(d);cnt.update(d.values());labels.append(g[0]);break
    return {p:f for p,f in occ.items() if p not in before},labels
def showcase(o):
    """Service staging beside existing display vehicles, not on their footprint."""
    T,F=decode(o);protected=existing_showcase_clearance(o)
    _,_,_,scripted,_=grid_load({(0,0):{k:v for k,v in o.items() if k not in ('place_vehicles','furniture')}})
    blocked=protected|scripted|set(F);FF=dict(F);clutter=[]
    for p,f in sorted(F.items()):
        if p in protected or p in scripted:continue
        if not any(w in f for w in ('bench','workstation','cabinet')):continue
        for q in neighbors(p):
            if q not in blocked and q not in FF and T.get(q) in ('t_grass','t_pavement') and min(q[0],q[1],23-q[0],23-q[1])>=1:
                FF[q]=fid('industrial_tool_board') if 'workstation' in f else fid('mesh_office_chair')
                break
        if len(clutter)<2:clutter.append({'item':'paper' if 'workstation' in f else 'bottle_plastic','x':p[0],'y':p[1],'chance':30,'amount':1})
    if not path_ok(T,FF,connectivity(T,F)):FF=F
    if FF!=F:encode(T,FF,24,24,o)
    if clutter:o.setdefault('place_item',[]).extend(clutter)
    return len(F),len(FF),len(clutter)

def compile_option(mod,name,z,i,selected,seen):
    objs={p:o for p,k,o in selected}
    if mod=='vehicle_engineering_expanded':
        result=collections.Counter()
        for o in objs.values():
            if id(o) in seen:continue
            b,a,c=showcase(o);result.update(before=b,after=a,clutter=c);seen.add(id(o))
        return dict(result)
    if any(o.keys()&{'palettes','mapping','place_nested','rotation'} for o in objs.values()):return {'skip':'dynamic mapgen'}
    if any(len(o.get('rows',[]))!=24 or any(len(r)!=24 for r in o['rows']) for o in objs.values()):return {'skip':'non-24 rows'}
    T,F,fixed,protected,vehicles=grid_load(objs)
    if any(not isinstance(v,str) or v not in DEFS for v in list(T.values())+list(F.values())):return {'skip':'unknown symbols'}
    seed=stable('activity',mod,name,z,i);rng=random.Random(seed);profile=profile_for(mod,name,z)
    roles,units=explicit_roles(mod,name,z,i)
    # Shared map objects cannot receive divergent option-specific placements.
    for (cx,cy),o in objs.items():
        if id(o) in seen:protected.update(rect(cx*24,cy*24,cx*24+23,cy*24+23))
    parking=plan(mod,name,z,T,F,protected,objs,seed)
    for _,_,area in parking:protected.update(area)
    FF=dict(F);old=connectivity(T,F);strict_old=comps({p for p,t in T.items() if pass_t(t) and p not in F})
    room_records=[];clutter=[];used=set();activity=collections.Counter()
    rooms=sorted(comps({p for p,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t and not transition(t)}),key=min)
    for r,room in enumerate(rooms):
        role=role_for(profile,room,F,roles)
        if role not in TARGET:continue
        delta,labels=add_room(room,role,FF,protected,rng,r,profile)
        FF.update(delta);activity.update(labels)
        room_records.append({'role':role,'tiles':len(room),'added':len(delta)})
        # Only contextual furniture surfaces; never compete with existing loot.
        surfaces=sorted(p for p in room if p not in protected and p not in used and p in FF and any(s in FF[p] for s in SURFACE))
        rng.shuffle(surfaces)
        for p in surfaces[:min(3,max(1,len(room)//40))]:
            if len(clutter)>=min(32,max(2,len(T)//110)):break
            if not CLUTTER.get(role):continue
            clutter.append((p,{'item':rng.choice(CLUTTER[role]),'x':p[0]%24,'y':p[1]%24,'chance':30,'amount':1}));used.add(p)
    # Check whole-floor walkability, including unoccupied access aisles.
    strict_new=comps({p for p,t in T.items() if pass_t(t) and p not in FF})
    def split(before,after):
        labels={p:i for i,c in enumerate(after) for p in c}
        return any(len({labels[p] for p in c if p in labels})>1 for c in before)
    if not path_ok(T,FF,old) or split(strict_old,strict_new):
        FF=dict(F);activity.clear();room_records=[]
        clutter=[(p,a) for p,a in clutter if p in F]
    for (cx,cy),o in objs.items():
        if id(o) in seen:continue
        t,f=decode(o);nf={p:FF[cx*24+p[0],cy*24+p[1]] for p in t if (cx*24+p[0],cy*24+p[1]) in FF}
        if nf!=f:encode(t,nf,24,24,o)
        for p,a in clutter:
            if (p[0]//24,p[1]//24)==(cx,cy):o.setdefault('place_item',[]).append(a)
        for coord,a,area in parking:
            if coord==(cx,cy):o.setdefault('place_vehicles',[]).append(a)
        seen.add(id(o))
    return {'before':len(F),'after':len(FF),'clutter':len(clutter),'vehicles':len(parking),'activities':dict(activity),'rooms':room_records,'walkable_before':sum(map(len,old)),'walkable_after':sum(map(len,connectivity(T,FF)))}
