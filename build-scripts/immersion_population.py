"""Contextual occupancy and bounded ordinary rewards; no unique prototype additions."""
from immersion_furnishing import *
from compile_immersion_fitout import stable,profile_for,explicit_roles
from immersion_complete_rooms import room_cells
from immersion_density import role_for
from immersion_vehicle_activity import existing_showcase_clearance
RESIDENT=('mon_zombie','mon_zombie','mon_zombie','mon_zombie_fat','mon_zombie_tough','mon_zombie_child','mon_zombie_runner','mon_feral_human_pipe')
CIVIL=('mon_zombie','mon_zombie','mon_zombie_fat','mon_zombie_tough','mon_zombie_runner','mon_zombie_cop','mon_feral_human_pipe')
RESEARCH=('mon_feral_scientist_scalpel','mon_feral_labsecurity_9mm','mon_feral_labsecurity_flashlight','mon_feral_soldier','mon_zombie_soldier','mon_zombie_labsecurity','mon_zombie_scientist','mon_zombie_hazmat')
EXPERIMENT=('ec_lp_breaker','ec_lp_nullstalker','ec_lp_revenant','ec_lp_host','ec_lp_sentinel','ec_lp_feral')
BUGS=('mon_ant','mon_ant_soldier','mon_sewer_rat')
# tiles per new candidate, cap per chunk; global monster multiplier still applies.
RATES={'lost_prototypes':(17,12),'megastructures':(22,10),'vertical_cataclysm':(23,9),'last_evacuation':(30,7),'aquatic_expansion':(45,5),'urban_diversity':(48,5),'underground_expansion':(48,5),'modern_homes':(75,3),'better_interiors':(75,3),'forgotten_places':(68,3),'renewable_industry':(58,4),'specialist_survivors':(75,2),'survivor_camp_plus':(100,2),'vehicle_engineering_expanded':(100,2)}
def add_record(objs,p,key,record):
    o=objs[p[0]//24,p[1]//24]
    o.setdefault(key,[]).append(dict(record,x=p[0]%24,y=p[1]%24))
def populate(mod,name,z,i,objs,seen):
    if z>0 and all(not any(indoor(v) for v in decode(o)[0].values()) for o in objs.values()):return {}
    T,F,_,protected,vehicles=grid_load(objs);profile=profile_for(mod,name,z);rng=random.Random(stable('population',mod,name,z,i))
    # Existing NPC-owned or scripted controlled camps remain peaceful; exterior
    # vehicle showcases are handled separately with no new enemy at rare hulls.
    if mod in ('survivor_camp_plus','specialist_survivors') and any(w in name for w in ('camp','survivor','settlement','outpost','clinic','repair')) and 'abandoned' not in name:return {}
    eligible={p for p,t in T.items() if indoor(t) and pass_t(t) and p not in F and p not in protected and 'door' not in t and not transition(t)}
    # Huge public plazas, terminals, shipyards and plants also have outside crowds.
    if mod in ('megastructures','last_evacuation','aquatic_expansion') and z==0:
        eligible.update(p for p,t in T.items() if t in ('t_pavement','t_pavement_y','t_sidewalk','t_dock') and p not in F and p not in protected)
    rate,cap=RATES[mod];counts=collections.Counter();roles,_=explicit_roles(mod,name,z,i)
    rooms=room_cells(T);role_by={};room_by={};limits={};occupancy=collections.Counter()
    for ri,r in enumerate(rooms):
        role=role_for(profile,r,F,roles);role_by.update(dict.fromkeys(r,role));room_by.update(dict.fromkeys(r,ri));limits[ri]=min(2,max(1,len(r)//12)) if role=='washroom' or len(r)<25 else max(2,len(r)//12)
    # Localized biome/occupancy by chunk, with clusters rather than a uniform grid.
    for coord,o in sorted(objs.items()):
        if id(o) in seen or o.get('place_vehicles') or any(o.get(k) for k in ('place_npcs','faction_owner')):continue
        cx,cy=coord;cells=rect(cx*24,cy*24,cx*24+23,cy*24+23)
        free=sorted(eligible&cells)
        if len(free)<8:continue
        count=min(cap,max(1,len(free)//rate))
        if rng.random()<.14:continue
        if profile=='residential':pool=RESIDENT
        elif mod=='lost_prototypes':pool=RESEARCH
        elif mod=='megastructures' and rng.random()<.12 and any(w in name for w in ('hydro','park','auto','satellite')):pool=BUGS
        else:pool=CIVIL
        anchor=rng.choice(free);rng.shuffle(free);free.sort(key=lambda p:abs(p[0]-anchor[0])+abs(p[1]-anchor[1]))
        # One or two localized groups, bounded by chunk. Keep exits clear.
        placed=0
        for p in free:
            if placed>=count:break
            ri=room_by.get(p)
            if ri is not None and occupancy[ri]>=limits[ri]:continue
            if ri is not None:occupancy[ri]+=1
            placed+=1
            monster=rng.choice(pool)
            if mod=='lost_prototypes' and z<0 and role_by.get(p) in ('lab','containment') and counts['experimental']<3 and rng.random()<.18:
                monster=rng.choice(EXPERIMENT);counts['experimental']+=1
            add_record(objs,p,'place_monster',{'monster':monster,'chance':80 if mod in ('lost_prototypes','megastructures','vertical_cataclysm') else 65,'one_or_none':True});counts['added']+=1
    return dict(counts)
# Direct ordinary items only; quantity and probability are bounded.
REWARDS={'armory':(('glock_19',22,1),('9mm',55,12),('flashlight',40,1)),
         'utility':(('multimeter',45,1),('soldering_iron',35,1),('duct_tape',45,1)),
         'janitorial':(('disinfectant',25,1),('soap',45,1)),
         'staff':(('paper',45,1),('pencil',45,1))}
LOCKED={'t_door_metal_locked','t_door_metal_interior_locked','t_door_metal_elocked'}
def loot(mod,name,z,i,objs,seen):
    if mod!='lost_prototypes' and mod!='megastructures':return {}
    T,F,_,protected,vehicles=grid_load(objs);rng=random.Random(stable('rewards',mod,name,z,i));counts=collections.Counter()
    for r in room_cells(T):
        if len(r)>40 or len(r)<8:continue
        doors={n for p in r for n in neighbors(p) if T.get(n) in LOCKED}
        if not doors:continue
        # Disambiguate our optional vaults from any existing prototype chambers:
        # exact side-room fixture pair + small size and no prior special reward.
        fs={F.get(p) for p in r}
        if {'f_imm_industrial_tool_cabinet','f_imm_security_monitoring_station'}<=fs:kind='armory'
        elif {'f_imm_industrial_tool_cabinet','f_imm_machine_shop_workbench'}<=fs:kind='utility'
        else:continue
        if counts[kind]>= (1 if kind=='armory' else 2):continue
        slots=[p for p in sorted(r) if F.get(p) in ('f_imm_industrial_tool_cabinet','f_imm_machine_shop_workbench','f_imm_security_monitoring_station') and p not in protected and not any(n in doors for n in neighbors(p)) and id(objs[p[0]//24,p[1]//24]) not in seen]
        if not slots:continue
        if any(p in protected for p in r if p not in F): # existing encounters OK; no overwrite
            pass
        counts[kind]+=1
        for j,(item,chance,amount) in enumerate(REWARDS[kind]):
            p=slots[j%len(slots)];add_record(objs,p,'place_item',{'item':item,'chance':chance,'amount':amount});counts['items']+=1
        # Supply a chance-based military credential on the unsecured approach,
        # never inside the room it unlocks.
        if kind=='armory' and any(T.get(d)=='t_door_metal_locked' for d in doors):
            door=min(doors);options=[p for p,t in T.items() if p not in r and p not in protected and p not in F and pass_t(t) and indoor(t) and 2<=abs(p[0]-door[0])+abs(p[1]-door[1])<=5 and id(objs[p[0]//24,p[1]//24]) not in seen]
            if options:
                p=min(options,key=lambda p:(abs(p[0]-door[0])+abs(p[1]-door[1]),p));add_record(objs,p,'place_item',{'item':'id_military','chance':45,'amount':1});counts['credentials']+=1
    return dict(counts)
