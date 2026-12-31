"""Whole-floor, purpose-complete side rooms with preserved scripted positions."""
from immersion_furnishing import *
from compile_immersion_fitout import stable,profile_for,explicit_roles,path_ok
from immersion_density import role_for
from apply_immersion_architecture import encode
from immersion_vehicle_activity import existing_showcase_clearance

FIXTURES={
 'bath':('f_imm_compact_toilet','f_imm_wall_mounted_basin','f_imm_corner_shower'),
 'kitchen':('f_imm_cream_refrigerator','f_imm_electric_range','f_imm_porcelain_kitchen_sink','f_imm_stone_kitchen_counter'),
 'closet':('f_imm_bedroom_wardrobe','f_imm_wooden_dresser'),
 'utility':('f_imm_industrial_tool_cabinet','f_imm_machine_shop_workbench'),
 'armory':('f_imm_industrial_tool_cabinet','f_imm_security_monitoring_station'),
 'staff':('f_imm_compact_computer_desk','f_imm_mesh_office_chair','f_imm_side_table'),
 'janitorial':('f_imm_industrial_wash_sink','f_imm_industrial_tool_cabinet'),
}
DIM={'bath':(4,4),'kitchen':(5,4),'closet':(4,4),'utility':(5,5),'armory':(6,5),'staff':(6,5),'janitorial':(4,4)}
def room_cells(T):
    return sorted(comps({p for p,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t and not transition(t)}),key=min)
def connected(points):
    return bool(points) and len(comps(points))==1
def carve(T,F,room,protected,kind,rng,metal=False):
    """Create a side room abutting existing walls. Preserve protected coordinates,
    relocate only ordinary furniture, and reject blocked or isolated approaches."""
    w,h=DIM[kind];x0,y0,x1,y1=bounds(room)
    if len(room)<max(38,w*h+22):return None
    candidates=[]
    for width,height in {(w,h),(h,w)}:
        if width>x1-x0+1 or height>y1-y0+1:continue
        for x in range(x0,x1-width+2):
            for y in range(y0,y1-height+2):
                block=rect(x,y,x+width-1,y+height-1)
                if not block<=room:continue
                # Existing walls on two perpendicular sides, new partition on others.
                edges=[{(x,j) for j in range(y,y+height)},{(x+width-1,j) for j in range(y,y+height)},{(j,y) for j in range(x,x+width)},{(j,y+height-1) for j in range(x,x+width)}]
                outside=[(-1,0),(1,0),(0,-1),(0,1)]
                for a in (0,1):
                    for b in (2,3):
                        if any(pass_t(T.get((p[0]+outside[i][0],p[1]+outside[i][1]))) for i in (a,b) for p in edges[i]):continue
                        wall=edges[1-a]|edges[5-b];inside=block-wall
                        if wall&protected or len(inside)<8:continue
                        if any(p in F and (p in protected or categories(F[p]) or short(F[p]) in FLOOR_CAPS) for p in block):continue
                        doors=[p for p in sorted(wall) if p not in (edges[1-a]&edges[5-b]) and any(n in inside for n in neighbors(p)) and any(n in room-block and n not in protected and pass_f(F.get(n)) for n in neighbors(p))]
                        if not doors:continue
                        if not connected(room-block):continue
                        score=sum(p in F for p in block)+rng.random()*2
                        candidates.append((score,block,wall,inside,doors))
    for _,block,wall,inside,doors in sorted(candidates,key=lambda x:x[0])[:25]:
        for door in doors:
            # Avoid locking a pre-existing room or required passage: only this new room.
            approach={n for n in neighbors(door) if n in room-block};entry={n for n in neighbors(door) if n in inside}
            if not approach or not entry:continue
            reader=None
            if kind=='armory':
                choices=[p for p in sorted(wall-{door}) if any(n in approach for n in neighbors(p)) or (p in neighbors(door) and any(n in room-block and pass_f(F.get(n)) for n in neighbors(p)))]
                if choices:reader=choices[0]
            door_id='t_door_c'
            if metal:door_id='t_door_metal_c'
            if kind=='armory':door_id='t_door_metal_locked' if reader else 't_door_metal_interior_locked'
            if kind=='utility' and metal:door_id='t_door_metal_elocked'
            trial={p:f for p,f in F.items() if p in room and p not in block}
            old={p:f for p,f in F.items() if p in room}
            # Keep furniture count and rare budgets; relocate displaced common items
            # away from the new room and its entrance, preferring adjacent walls.
            displaced=[F[p] for p in sorted(block) if p in F]
            dest=sorted(room-block-protected-set(trial)-approach,key=lambda p:(sum(n in room for n in neighbors(p)),p))
            if len(dest)<len(displaced):continue
            for p,f in zip(dest,displaced):trial[p]=f
            # New fixtures occupy wall-side cells, never access/loot/stair points.
            free=sorted(inside-protected-entry,key=lambda p:(sum(n in inside for n in neighbors(p)),p))
            if len(free)<len(FIXTURES[kind]):continue
            chosen=dict(zip(free,FIXTURES[kind]));trial.update(chosen)
            if len(chosen)>int(len(inside)*.5):continue
            walk={p for p in room-wall|{door} if pass_f(trial.get(p))}
            # Compare old reachable components, treating the new openable door as travel.
            before=comps({p for p in room if pass_f(old.get(p))});after=comps(walk)
            label={p:i for i,c in enumerate(after) for p in c}
            if any(len({label[p] for p in c if p in label})>1 for c in before):continue
            if not entry&walk or not approach&walk or door not in walk:continue
            for p in wall:T[p]=door_id if p==door else 't_concrete_wall' if metal else 't_wall'
            if reader:T[reader]='t_card_military'
            if kind in ('bath','kitchen'):
                for p in inside-protected:T[p]='t_linoleum_gray'
            for p in room:F.pop(p,None)
            F.update(trial);protected.update(wall|entry|approach|set(chosen))
            return {'kind':kind,'door':door,'reader':reader,'inside':inside,'fixtures':chosen}
    return None
def kitchenette(T,F,room,protected):
    """Compact studio kitchen: contiguous wall-side fixtures, preserving furniture."""
    ids=FIXTURES['kitchen']
    for x,y in sorted(room):
        for dx,dy in ((1,0),(0,1)):
            line=[(x+j*dx,y+j*dy) for j in range(len(ids))]
            if any(p not in room or p in F or p in protected for p in line):continue
            if not all(any(n not in room for n in neighbors(p)) for p in line):continue
            proposal=dict(zip(line,ids))
            old=comps({p for p in room if pass_f(F.get(p))});new=comps({p for p in room if pass_f((F|proposal).get(p))})
            labels={p:i for i,c in enumerate(new) for p in c}
            if any(len({labels[p] for p in c if p in labels})>1 for c in old):continue
            F.update(proposal);protected.update(line)
            return {'kind':'kitchenette','door':None,'reader':None,'inside':set(line),'fixtures':proposal}
    return None
def architecture(mod,name,z,i,objs,stage,seen):
    T,F,fixed,protected,vehicles=grid_load(objs)
    if any(not isinstance(v,str) or v not in DEFS for v in list(T.values())+list(F.values())):return {},[]
    for (cx,cy),o in objs.items():
        if id(o) in seen or any(o.get(k) for k in ('place_npcs','faction_owner')):protected.update(rect(cx*24,cy*24,cx*24+23,cy*24+23))
    # Preserve all chunk edges as well as old fixtures and stair approaches.
    protected.update(p for p in T if any(n not in T for n in neighbors(p)))
    BT=T.copy();BF=F.copy();old=connectivity(T,F);rng=random.Random(stable(stage,mod,name,z,i));profile=profile_for(mod,name,z)
    roles,units=explicit_roles(mod,name,z,i);records=[]
    rooms=room_cells(T)
    if stage in ('residential','residential_bath'):
        if profile!='residential' or z<0:return {},[]
        for room in rooms:
            role=role_for(profile,room,F,roles)
            if role not in ('living','bedroom') or len(room)<65:continue
            if stage=='residential_bath' and role!='living':continue
            # Large private living suites receive dedicated kitchens, washrooms
            # and closets; bedrooms receive private storage where size permits.
            remaining=set(room)
            wanted=['kitchen','bath','closet'] if role=='living' and len(room)>=110 else ['kitchen','bath'] if role=='living' and len(room)>=80 else ['closet']
            if stage=='residential_bath':
                # A directly adjoining bathroom already counts as private facilities.
                ds={n for p in room for n in neighbors(p) if 'door' in T.get(n,'')}
                adjoining=[r for r in rooms if r is not room and any(n in ds for p in r for n in neighbors(p))]
                if any('toilet' in F.get(p,'') for r in adjoining+[room] for p in r):continue
                wanted=['bath']
            for kind in wanted:
                result=carve(T,F,remaining,protected,kind,rng)
                if not result and kind=='bath':
                    original=DIM['bath'];DIM['bath']=(5,5)
                    try:result=carve(T,F,remaining,protected,kind,rng)
                    finally:DIM['bath']=original
                if result:
                    records.append(result);remaining-=result['inside'];remaining={p for p in remaining if indoor(T[p])}
                elif kind=='kitchen':
                    result=kitchenette(T,F,remaining,protected)
                    if result:records.append(result)
    elif stage=='security':
        if mod!='lost_prototypes' and not (mod=='megastructures' and any(k in name for k in ('airport','satellite','hydro','auto'))):return {},[]
        cap=3 if mod=='lost_prototypes' else 1
        for room in sorted(rooms,key=lambda c:-len(c)):
            if len(records)>=cap:break
            if len(room)<65 or not any(p in F for p in room):continue
            role=role_for(profile,room,F,roles)
            if role not in ('lab','containment','security','office','workshop','assembly','stores','clinic'):continue
            kind='armory' if len(records)==0 else 'utility'
            result=carve(T,F,room,protected,kind,rng,metal=True)
            if result:records.append(result)
    elif stage=='support':
        if profile=='camp' or mod=='vehicle_engineering_expanded':return {},[]
        # Avoid residential and security rework; use support spaces off larger
        # public/industrial rooms, not corridors or narrow maritime workshops.
        if mod in ('lost_prototypes','vertical_cataclysm','modern_homes','better_interiors'):return {},[]
        cap=4 if mod in ('megastructures','aquatic_expansion','last_evacuation') else 2
        for room in sorted(rooms,key=lambda c:-len(c)):
            if len(records)>=cap:break
            if len(room)<75 or not any(p in F for p in room):continue
            role=role_for(profile,room,F,roles)
            if role in ('skip','washroom','bedroom','kitchen'):continue
            kind=['janitorial','staff','utility'][len(records)%3]
            result=carve(T,F,room,protected,kind,rng,metal=profile in ('plant','shipyard','industrial'))
            if result:records.append(result)
    if not records:return {},[]
    if not path_ok(T,F,old) or any(T[p]!=BT[p] for p in fixed) or any(F.get(p)!=BF.get(p) for p in fixed):return {'rejected':len(records)},[]
    for (cx,cy),o in objs.items():
        if id(o) in seen:continue
        t,f=decode(o);nt={p:T[cx*24+p[0],cy*24+p[1]] for p in t};nf={p:F[cx*24+p[0],cy*24+p[1]] for p in t if (cx*24+p[0],cy*24+p[1]) in F}
        if nt!=t or nf!=f:encode(nt,nf,24,24,o)
    return dict(collections.Counter(r['kind'] for r in records)),records
