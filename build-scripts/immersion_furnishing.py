"""Deterministic whole-floor furnishing compiler; no engine code or game-side dependencies."""
import sys,random,json,collections,math,copy
from pathlib import Path
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parents[1]
from whole_building_architecture import floor_groups,transition,rect
from apply_immersion_architecture import indoor,pass_t,pass_f,comps,neighbors,bounds,DEFS,ROOMS
from refine_immersion_architecture import decode
SEED=12345
PROFILES={
'luxury tower':{'style':'coordinated oak, stone and upholstered furniture','roles':'living dining kitchen bedrooms ensuite laundry office lobby','density':(0.24,0.46)},
'blacksite':{'style':'clinical steel, resin, secure apparatus','roles':'wet labs containment observation decontamination ward security','density':(0.28,0.48)},
'plant':{'style':'industrial fabrication, assembly and inspection','roles':'assembly workshop electrical inspection stores office restrooms','density':(0.16,0.32)},
'shipyard':{'style':'marine engine, winch, welding, rigging','roles':'engine rigging welding stores office mess washroom','density':(0.17,0.34)},
'shelter':{'style':'coordinated secure residential, not improvised camp','roles':'bedroom living meeting kitchen pantry clinic washroom security','density':(0.30,0.50)},
'camp':{'style':'salvaged, utilitarian, portable','roles':'bunks mess sanitation clinic workshop guard stores','density':(0.20,0.38)},
'evacuation':{'style':'temporary medical and public transport','roles':'triage waiting intake medical staff staging sanitation','density':(0.15,0.35)}
}
ROLE_CAPS={'assembly':.32,'workshop':.36,'electrical':.27,'engine':.33,'rigging':.30,'welding':.34,'stores':.28,'office':.42,'mess':.38,'washroom':.40,'bedroom':.45,'clinic':.40,'kitchen':.43,'pantry':.34,'meeting':.42,'security':.32,'living':.43,'lab':.46,'containment':.35,'retail':.36,'recreation':.34}
# Default 1 per semantic room; exceptions only repeated functional elements.
REPEAT={'roller_conveyor_segment':120,'assembly_workbench':16,'machine_shop_workbench':12,'industrial_tool_board':8,'industrial_tool_cabinet':7,'automated_assembly_arm':12,'conveyor_drive_unit':12,'machinery_control_panel':4,'inspection_workstation':5,'mesh_office_chair':12,'visitor_chair':12,'linen_armchair':2,'f_indoor_plant':1,'f_table':8,'stackable_meeting_chair':16,'ship_mess_bench':12,'guard_station_bench':6,'steel_kitchen_counter':12,'stone_kitchen_counter':12,'oak_kitchen_counter':12,'resin_lab_counter':8,'stainless_lab_counter':8,'modern_sectional':5,'velvet_sectional':5,'fabric_sofa':3,'leather_sofa':3,'compact_nightstand':4,'steel_bunk_bed':6,'bedroom_wardrobe':4,'wall_mounted_basin':3,'porcelain_toilet':3,'office_filing_unit':3,'laboratory_equipment_cabinet':3,'specimen_observation_cabinet':2,'stainless_lab_counter':16,'resin_lab_counter':16,'electrical_control_cabinet':8,'electrical_conduit_bank':8,'f_table':8,'f_chair':12,'f_rack':8,'f_locker':6,'f_counter':8,'f_metal_crate_o':6}
FLOOR_CAPS={'marble_bust':1,'bronze_sculpture':1,'stone_sculpture':1,'decorative_flag_stand':1,'f_globe':1,'mass_spectrometer_housing':1,'floor_centrifuge':1,'radiography_equipment':1,'dialysis_station':1,'hydraulic_press':8,'precision_lathe':10,'deck_winch_housing':8,'anchor_windlass_housing':5,'marine_engine_housing':8,'bridge_navigation_console':2,'radar_display_station':2}
def fid(s):
    x=s if s.startswith('f_') else 'f_imm_'+s
    assert x in DEFS,x
    return x
def short(x):return x.removeprefix('f_imm_')
def G(name,rows,legend,prefer=(.5,.5),wall=False,rotate=True):
    cells={(x,y):fid(legend[c]) for y,row in enumerate(rows) for x,c in enumerate(row) if c!='.'}
    shapes=[]
    for rot in range(4 if rotate else 1):
        d={}
        for (x,y),f in cells.items():
            for _ in range(rot):x,y=-y,x
            d[x,y]=f
        a,b,_,_=bounds(d);d={(x-a,y-b):f for (x,y),f in d.items()}
        if d not in shapes:shapes.append(d)
    return name,shapes,prefer,wall
def groups(role,style,large):
    C='steel_kitchen_counter'; W='machine_shop_workbench'; D='industrial_tool_cabinet'; S='mesh_office_chair'
    def g(n,r,l,p=(.5,.5),w=False,rot=True):return G(n,r,l,p,w,rot)
    if role=='assembly':
        return [
        g('production line',['ACCCCCCCCD','..W..W..I.'],{'A':'automated_assembly_arm','C':'roller_conveyor_segment','D':'conveyor_drive_unit','W':'assembly_workbench','I':'inspection_workstation'},(.5,.25),False,False),
        g('parallel assembly line',['DCCCCCCCA','..W..W...'],{'A':'automated_assembly_arm','C':'roller_conveyor_segment','D':'conveyor_drive_unit','W':'assembly_workbench'},(.5,.7),False,False),
        g('quality assurance cell',['TWWI','.S..'],{'T':'industrial_tool_board','W':W,'I':'inspection_workstation','S':S},(.13,.5),True),
        g('maintenance bay',['BDPW'],{'B':'industrial_tool_board','D':D,'P':'twin_tank_compressor','W':W},(.85,.8),True),
        g('controls',['MP'],{'M':'machinery_control_panel','P':'hydraulic_power_unit'},(.83,.1),True),
        ]
    if role in ('workshop','welding','engine','rigging','electrical'):
        machines={'workshop':['precision_lathe','metal_bandsaw','bench_drill_press','hydraulic_press'],'welding':['welding_workbench','twin_tank_compressor','bench_drill_press','hydraulic_power_unit'],'engine':['marine_engine_housing','engine_room_control_station','bilge_pump_housing','industrial_pump_housing'],'rigging':['deck_winch_housing','anchor_windlass_housing','hose_reel_station','deck_mooring_bitts'],'electrical':['electrical_control_cabinet','electrical_conduit_bank','hydraulic_power_unit','ventilation_filtration_unit']}[role]
        w='welding_workbench' if role=='welding' else W
        return [
        g('main maintenance bay',['AWB','..S'],{'A':machines[style%4],'W':w,'B':'industrial_tool_board','S':S},(.25,.16),True),
        g('equipment and repair cell',['M.W','..W','T.D'],{'M':machines[(style+1)%4],'W':W,'D':D,'T':machines[(style+2)%4]},(.6,.47)),
        g('secondary work surface',['DWWB','..S.'],{'D':D,'W':W,'B':'industrial_tool_board','S':S},(.85,.85),True),
        g('power and tools',['PMD'],{'P':machines[(style+3)%4],'M':'machinery_control_panel','D':D},(.12,.85),True),
        g('inspection bench',['IWS'],{'I':'inspection_workstation','W':W,'S':S},(.85,.18),True),
        g('secure equipment bank',['DD'],{'D':D},(.3,.82),True)]
    if role in ('lab','containment'):
        bench='stainless_lab_counter' if style%2==0 else 'resin_lab_counter'
        instrument=['mass_spectrometer_housing','electron_microscope_station','gas_chromatography_unit','floor_centrifuge'][style%4]
        primary='containment_pod_housing' if role=='containment' else instrument
        return [
            g('wet bench',['HCCSCA','..M.M.'],{'H':'laboratory_fume_hood','C':bench,'S':'wall_mounted_basin','A':'laboratory_equipment_cabinet','M':S},(.4,.1),True),
            g('primary experiment',['.M...','PCCTQ','..M..'],{'P':primary,'C':bench,'T':'research_monitoring_console','Q':'specimen_observation_cabinet','M':S},(.5,.47)),
            g('specimen preparation',['BCCF','.M..'],{'B':'biosafety_work_cabinet','C':bench,'F':'sample_freezer_cabinet','M':S},(.85,.85),True),
            g('emergency control',['GE'],{'G':'security_monitoring_station','E':'chemical_emergency_eyewash'},(.12,.85),True),
            g('documentation station',['DFA','M..'],{'D':'white_workstation_desk','F':'office_filing_unit','A':'laboratory_equipment_cabinet','M':S},(.85,.3),True),
            g('sterilization island',['UCC','..M'],{'U':'clinical_sterilization_unit','C':bench,'M':S},(.52,.82))]
    if role=='retail':
        return [g('cash and service',['CS'],{'C':'convenience_checkout','S':S},(.8,.1),True),
                g('merchandise display',['R.R','R.R'],{'R':'f_rack'},(.4,.5)),
                g('featured display',['DG'],{'D':'low_product_display_stand','G':'glass_retail_display'},(.2,.2),True)]
    if role=='recreation':
        return [g('leisure focal point',['.S.','SBS','.S.'],{'S':'visitor_chair','B':'club_billiard_table'},(.5,.5)),
                g('arcade wall',['AM'],{'A':'retro_arcade_cabinet','M':'modern_arcade_cabinet'},(.2,.1),True),
                g('rest and refreshment',['SLT'],{'S':'fabric_sofa','L':'modern_standing_lamp','T':'side_table'},(.85,.85),True)]
    if role in ('stores','pantry'):
        storage='f_rack'
        return [g('organized storage row',['RRRR'],{'R':storage},(.25,.1),True),g('second stock bank',['RRRR'],{'R':storage},(.75,.85),True),
                g('inventory bench',['DWS'],{'D':D,'W':W,'S':S},(.1,.55),True),
                g('cold storage' if role=='pantry' else 'staging',['FP'],{'F':'chest_freezer' if role=='pantry' else 'f_metal_crate_o','P':'restaurant_preparation_table' if role=='pantry' else 'f_metal_crate_o'},(.85,.4),True)]
    if role in ('office','security'):
        return [g('staff workstation',['DF','S.'],{'D':'executive_walnut_desk' if role=='office' else 'security_monitoring_station','F':'office_filing_unit','S':'executive_office_chair'},(.25,.15),True),
                g('visitor seating',['S.T.S'],{'S':'visitor_chair','T':'round_coffee_table'},(.7,.65)),
                g('records and office support',['FFP'],{'F':'office_filing_unit','P':'office_printer_station'},(.9,.1),True),
                g('secondary workstation',['DS'],{'D':'compact_computer_desk','S':S},(.15,.85),True),
                g('staff rest area',['BC'],{'B':'compact_loveseat','C':'side_table'},(.8,.85),True)]
    if role in ('mess','meeting','living'):
        return [g('conversation area',['BBB','.T.','S.S'],{'B':'modern_sectional' if role=='living' else 'fabric_sofa','T':'oak_coffee_table','S':'linen_armchair'},(.2,.25),True) if role=='living' else g('shared table',['.S.S.','..T..','.S.S.'],{'S':'visitor_chair','T':'conference_table'},(.4,.32)) if role=='meeting' else g('shared mess table',['SSS','TTT','SSS'],{'S':'ship_mess_bench','T':'f_table'},(.4,.32)),
                g('media and reading wall',['MBL'],{'M':'media_console','B':'low_bookcase','L':'brass_standing_lamp'},(.85,.13),True),
                g('second seating group',['S.T.S'],{'S':'visitor_chair','T':'round_meeting_table'},(.7,.75)),
                g('refreshments',['CCF'],{'C':'stone_kitchen_counter','F':'compact_undercounter_fridge'},(.1,.85),True),
                g('single decorative accent',['P'],{'P':'indoor_ficus_planter'},(.85,.85),True),g('quiet secondary lounge',['B.T','..S'],{'B':'compact_loveseat','T':'side_table','S':'leather_club_chair'},(.15,.65),True)]
    if role=='bedroom':
        return [g('primary sleeping area',['NBN','...','..D'],{'N':'compact_nightstand','B':'luxury_panel_bed' if style%2==0 else 'upholstered_bed','D':'wooden_dresser'},(.25,.20),True),
                g('wardrobe wall',['WW'],{'W':'bedroom_wardrobe'},(.9,.15),True),
                g('private reading nook',['LS','T.'],{'L':'modern_standing_lamp','S':'leather_club_chair','T':'side_table'},(.75,.75)),
                g('personal work surface',['DS'],{'D':'compact_computer_desk','S':S},(.1,.85),True),g('dress and storage corner',['DWM'],{'D':'wooden_dresser','W':'bedroom_wardrobe','M':'large_framed_mirror'},(.8,.9),True),g('window-side seating',['BT'],{'B':'compact_loveseat','T':'oak_coffee_table'},(.5,.1),True)]
    if role=='kitchen':
        return [g('continuous kitchen counter',['FCCSCRO'],{'F':'brushed_steel_refrigerator','C':'stone_kitchen_counter','S':'double_basin_kitchen_sink','R':'electric_range','O':'built_in_dishwasher'},(.5,.1),True),
                g('preparation island',['III','.S.'],{'I':'stone_kitchen_counter','S':'visitor_chair'},(.5,.65)),
                g('small dining nook',['S.T.S'],{'S':'visitor_chair','T':'round_meeting_table'},(.85,.8)),
                g('storage wall',['CC'],{'C':'stone_kitchen_counter'},(.1,.8),True),
                g('compact kitchen fallback',['FSC'],{'F':'compact_undercounter_fridge','S':'porcelain_kitchen_sink','C':'stone_kitchen_counter'},(.1,.2),True)]
    if role=='washroom':
        return [g('sanitary fixtures',['T.WS'],{'T':'porcelain_toilet','W':'vanity_basin','S':'glass_shower_cubicle'},(.5,.1),True),g('towel and wash station',['WM'],{'W':'wall_mounted_basin','M':'vanity_mirror'},(.85,.9),True)]
    if role=='clinic':
        return [g('medical treatment bay',['.PI','B.T'],{'P':'patient_monitoring_workstation','I':'iv_infusion_stand','B':'adjustable_hospital_bed','T':'side_table'},(.3,.25)),g('clinical utility bench',['SCU'],{'S':'wall_mounted_basin','C':'stainless_lab_counter','U':'clinical_sterilization_unit'},(.75,.1),True),g('exam and records',['EDS'],{'E':'examination_couch','D':'white_workstation_desk','S':'mesh_office_chair'},(.8,.8),True),g('medical supply and hygiene',['CAS'],{'C':'stainless_lab_counter','A':'laboratory_equipment_cabinet','S':'chemical_emergency_eyewash'},(.1,.85),True),g('staff observation desk',['DS'],{'D':'compact_computer_desk','S':'visitor_chair'},(.8,.5),True)]
    return []
def classify(profile,room,F):
    x0,y0,x1,y1=bounds(room);f=[short(F[q]) for q in room if q in F]
    if len(room)<11 or min(x1-x0,y1-y0)<2:return None
    count=lambda words:sum(any(w in i for w in words) for i in f)
    if not f:return None
    if profile not in ('plant','shipyard','shelter'):
        from apply_immersion_architecture import shape_hint
        hint=shape_hint(f,len(room))
        roles={'bed':'bedroom','bunks':'bedroom','bath':'washroom','kitchen':'kitchen','island':'kitchen','lounge':'living','dining':'mess','meeting':'meeting','office':'office','study':'office','reception':'office','checkpoint':'security','control':'security','clinical':'clinic','ward':'clinic','lab':'lab','containment':'containment','workshop':'workshop','machine':'workshop','assembly':'assembly','storage':'stores','utility':'electrical','deck':'rigging','checkout':'retail','fitness':'recreation','arcade':'recreation','games':'recreation'}
        return roles.get(hint) or ('office' if profile=='corporate' else 'stores' if profile=='industrial' else 'living' if profile=='residential' else 'lab' if profile=='blacksite' else 'security' if profile=='evacuation' else 'workshop')
    if profile=='shelter':
        scores={'bedroom':count(['bed','cot','wardrobe']),'clinic':count(['exam','infusion','monitoring_patient'])*2,'kitchen':count(['range','sink','kitchen']),'pantry':count(['freezer','commercial_upright','preparation'])*2,'washroom':count(['toilet','mirror','shower'])*2,'meeting':count(['guard_station','flag','picnic','seating'])}
        role=max(scores,key=scores.get);return role if scores[role] else 'living'
    if profile=='plant':
        scores={'assembly':count(['conveyor','assembly_arm','assembly_workbench'])*2,'workshop':count(['lathe','drill','welding','workbench','bandsaw','press']),'electrical':count(['electrical','transformer','power_unit'])*2,'office':count(['desk','office','reception'])*2,'washroom':count(['toilet','basin','shower'])*3,'mess':count(['table','kitchen','sofa','chair']),'stores':count(['rack','crate','locker'])}
    else:
        scores={'engine':count(['marine_engine','engine_room','bilge','pump'])*3,'rigging':count(['winch','windlass','hose','mooring'])*2,'welding':count(['workbench','welding','tool_board']),'office':count(['desk','office','reception','checkpoint_counter'])*2,'washroom':count(['toilet','basin','shower'])*3,'mess':count(['mess','kitchen','diner','chair']),'stores':count(['crate','rack','locker'])}
    role=max(scores,key=scores.get);return role if scores[role] else ('workshop' if profile=='plant' else 'welding')
ROLE_SHAPES={
'bedroom':{'bed','bunks'},'washroom':{'bath'},'kitchen':{'kitchen','island'},'pantry':{'storage'},'living':{'lounge','cinema','music','gallery'},'office':{'office','study','reception'},'meeting':{'meeting'},'mess':{'dining'},'clinic':{'clinical','ward'},'lab':{'lab'},'containment':{'containment','control'},'security':{'checkpoint','control'},'workshop':{'workshop','machine'},'assembly':{'assembly'},'electrical':{'utility','control'},'rigging':{'deck'},'engine':{'machine','deck'},'welding':{'workshop','machine'},'stores':{'storage'},'retail':{'checkout','display'},'recreation':{'fitness','arcade','games'}}
PROFILE_COLLECTIONS={
'residential':{'luxury_residential','everyday_residential','kitchens_and_food','sanitation_and_service','recreation_and_public'},
'blacksite':{'research','clinical','security_and_response','sanitation_and_service'},
'plant':{'precision_industry','production_and_utilities','corporate','sanitation_and_service'},
'shipyard':{'maritime','precision_industry','production_and_utilities','corporate','sanitation_and_service'},
'shelter':{'luxury_residential','everyday_residential','clinical','security_and_response','kitchens_and_food','sanitation_and_service'},
'corporate':{'corporate','retail_and_hospitality','sanitation_and_service','kitchens_and_food'},
'industrial':{'precision_industry','production_and_utilities','corporate','sanitation_and_service'},
'evacuation':{'security_and_response','clinical','retail_and_hospitality','survivor_and_rural'},
'camp':{'survivor_and_rural','everyday_residential','sanitation_and_service','clinical'},
'retail':{'retail_and_hospitality','recreation_and_public','kitchens_and_food','corporate'}
}
def catalog_group(role,profile,style,old):
    """A named room layout is an optional secondary arrangement; never forced."""
    choices=[r for r in ROOMS if r['shape'] in ROLE_SHAPES.get(role,set()) and r['collection'] in PROFILE_COLLECTIONS.get(profile,set())]
    if not choices:return None
    choices.sort(key=lambda r:(-len(set(old)&{f for x,y,f in r['layouts'][0]['furniture']}),r['id']))
    r=choices[style%min(4,len(choices))];layout=r['layouts'][(style//2)%4]
    shape={(x,y):f for x,y,f in layout['furniture']}
    x0,y0,_,_=bounds(shape);shape={(x-x0,y-y0):v for (x,y),v in shape.items()}
    return ('catalog: '+r['id']+'/'+layout['id'],[shape],(.7,.68),False)
def ranges(v):return range(v[0],v[1]+1) if isinstance(v,list) else [v]
def grid_load(selected):
    """Assemble chosen mapgen objects and reserve scripted/unique gameplay cells."""
    T={};F={};fixed=set();protected=set();vehicles=set()
    for (cx,cy),o in sorted(selected.items()):
        t,f=decode(o)
        T.update({(cx*24+x,cy*24+y):v for (x,y),v in t.items()});F.update({(cx*24+x,cy*24+y):v for (x,y),v in f.items()})
        if o.get('place_vehicles'):vehicles.update(rect(cx*24,cy*24,cx*24+23,cy*24+23))
        for kind,records in o.items():
            if not kind.startswith('place_') or not isinstance(records,list):continue
            for a in records:
                if not isinstance(a,dict) or 'x' not in a or 'y' not in a:continue
                ps={(cx*24+x,cy*24+y) for x in ranges(a['x']) for y in ranges(a['y'])}
                if kind in ('place_loot','place_items'):
                    fixed.update(ps & set(F));protected.update(ps)
                else:protected.update(ps)
    for p,t in T.items():
        if 'door' in t or transition(t):
            protected.add(p);protected.update(neighbors(p))
        if t.startswith('t_imm_light'):protected.add(p)
    fixed.update(p for p,f in F.items() if f.startswith('f_ec_') or p in vehicles or p in protected or not indoor(T[p]))
    protected.update(fixed|vehicles)
    return T,F,fixed,protected,vehicles

def no_new_disconnect(room,occ,baseline):
    # Do not split any previously walkable component. Preserve actual
    # passability AND preserve an unoccupied walking aisle.
    for strict in (True,False):
        def free(d):return room-{q for q,f in d.items() if strict or not pass_f(f)}
        old=free(baseline);new=free(occ)
        if not new:return False
        if len(comps(new))>len(comps(old)):return False
    return True
def candidates(g,zone,occ,protected,rng,room):
    name,shapes,prefer,wall=g
    x0,y0,x1,y1=bounds(zone);cx=x0+(x1-x0)*prefer[0];cy=y0+(y1-y0)*prefer[1]
    anchors=sorted(zone,key=lambda q:abs(q[0]-cx)+abs(q[1]-cy)+rng.random()*2)
    for x,y in anchors:
        for s in shapes:
            d={(x+dx,y+dy):f for (dx,dy),f in s.items()}
            if not all(p in zone and p not in occ and p not in protected for p in d):continue
            if wall and not any(any(n not in room for n in neighbors(p)) for p in d):continue
            yield d
def connectivity(T,F):
    return comps({q for q,t in T.items() if pass_t(t) and pass_f(F.get(q))})
DECOR_CATEGORIES={
    'globe':{'f_globe'},'sculpture':{'f_imm_marble_bust','f_imm_bronze_sculpture','f_imm_stone_sculpture','f_imm_decorative_column_sculpture'},
    'planter':{'f_imm_indoor_bamboo_planter','f_imm_indoor_ficus_planter','f_imm_ceramic_interior_planter','f_indoor_plant'},
    'tv':{'f_imm_television_cabinet','f_television','f_tv'},'piano':{'f_imm_upright_piano'},
    'rare_lab':{'f_imm_mass_spectrometer_housing','f_imm_floor_centrifuge','f_imm_radiography_equipment','f_imm_dialysis_station'}
}
# Caps: room, apartment/unit, floor, building. Without reviewed unit labels,
# treating the floor as one unit is deliberately stricter than inventing units.
CATEGORY_CAPS={'globe':(1,1,2,8),'sculpture':(1,1,2,6),'planter':(2,3,8,48),'tv':(1,2,8,40),'piano':(1,1,1,3),'rare_lab':(1,2,4,16)}
def categories(f):
    return [c for c,ids in DECOR_CATEGORIES.items() if f in ids]
class ScopeBudget:
    """Tracks family-level counts in explicit room, unit, floor and building scopes."""
    def __init__(self,building=None):
        self.building=building if building is not None else collections.Counter()
        self.floor=collections.Counter();self.units=collections.defaultdict(collections.Counter)
    def allows(self,unit,room,delta):
        counts=lambda fs:collections.Counter(c for f in fs for c in categories(f))
        d=counts(delta);rc=counts(room)
        return all(all(n+ledger[c]<=cap for ledger,cap in zip((rc,self.units[unit],self.floor,self.building),CATEGORY_CAPS[c])) for c,n in d.items())
    def add(self,unit,fs,sign=1):
        for f in fs:
            for c in categories(f):
                self.units[unit][c]+=sign;self.floor[c]+=sign;self.building[c]+=sign
def simulate(T,F,fixed,protected,profile,*,seed=SEED,roles=None,units=None,building=None):
    rooms=sorted(comps({q for q,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t and not transition(t)}),key=lambda c:min(c))
    budget=ScopeBudget(building);units=units or {};roles=roles or {}
    for p,f in F.items():budget.add(units.get(p,'unassigned'),[f])
    FF=dict(F);stats=[];floorcount=collections.Counter(F[q] for q in fixed if q in F);rolecount=collections.Counter()
    for idx,room in enumerate(rooms):
        role=collections.Counter(roles[p] for p in room if p in roles).most_common(1)[0][0] if any(p in roles for p in room) else classify(profile,room,F)
        if role is None or role not in ROLE_CAPS:continue
        baseline={p:F[p] for p in room if p in F};base={p:f for p,f in baseline.items() if p in fixed}
        # Do not modify vehicle chunks; other tiles may still be furnished.
        zone=room-protected
        if len(zone)<12:continue
        style=rolecount[role];rolecount[role]+=1;occ=dict(base);placed=[];rng=random.Random(seed+idx*101);unit=units.get(min(room),"unassigned")
        for p,f in baseline.items():
            if p not in base:budget.add(units.get(p,"unassigned"),[f],-1)
        # Logical zones inside large halls share clear three-tile cross aisles.
        x0,y0,x1,y1=bounds(room);zones=[]
        if len(room)>220 and role in ('assembly','workshop','engine','rigging','welding','electrical','stores'):
            for y in range(y0,y1+1,11):
                for x in range(x0,x1+1,14):
                    a=room & rect(x,y,min(x+10,x1),min(y+8,y1))
                    if len(a)>25:zones.append(a)
        if not zones:zones=[room]
        target=int(len(room)*ROLE_CAPS[role]);cnt=collections.Counter(occ.values())
        for zi,a in enumerate(zones):
            patterns=groups(role,style+zi,len(room)>220)
            fallback=catalog_group(role,profile,style+zi,baseline.values())
            if fallback:patterns.append(fallback)
            for g in patterns:
                delta=collections.Counter(g[1][0].values())
                if len(occ)+sum(delta.values())>target:continue
                if any(cnt[f]+n>REPEAT.get(short(f),1) for f,n in delta.items()):continue
                if any(floorcount[f]+cnt[f]-sum(v==f for v in base.values())+n>FLOOR_CAPS.get(short(f),99999) for f,n in delta.items()):continue
                newfs=[f for p,f in occ.items() if p not in base]
                if not budget.allows(unit,base.values(),newfs+[f for f,n in delta.items() for _ in range(n)]):continue
                for trial,d in enumerate(candidates(g,a,occ,protected,rng,room)):
                    if trial>=30:break
                    proposal=occ|d
                    if not no_new_disconnect(room,proposal,base):continue
                    occ=proposal;cnt.update(delta);placed.append(g[0]);break
        if not placed or not no_new_disconnect(room,occ,baseline):
            for p,f in baseline.items():
                if p not in base:budget.add(units.get(p,"unassigned"),[f])
            continue
        for p in room:FF.pop(p,None)
        FF.update(occ);floorcount.update(f for p,f in occ.items() if p not in base);budget.add(unit,[f for p,f in occ.items() if p not in base])
        stats.append({'room':idx,'role':role,'tiles':len(room),'before':len(baseline),'after':len(occ),'groups':placed})
    old=connectivity(T,F);new=connectivity(T,FF);lookup={p:i for i,c in enumerate(new) for p in c}
    # Require all surviving old walkable cells in each original component to
    # share one new component; no new isolated walkable islands.
    splits=sum(len({lookup[p] for p in c if p in lookup})>1 for c in old)
    if splits: return F,[],{"rejected":"connectivity","split_existing_components":splits}
    assert all(FF.get(p)==F.get(p) for p in fixed)
    return FF,stats,{'walkable_before':sum(map(len,old)),'walkable_after':sum(map(len,new)),'components_before':len(old),'components_after':len(new),'split_existing_components':splits}
