#!/usr/bin/env python3
"""Author the two architectural benchmarks, then slice their complete floors.

The layouts are room-by-room blueprints, not BSP partitions or random room
scatter. Furniture is placed in functional groups. All previous loot and
encounter payloads are carried over within their original floor and variant.
"""
from collections import defaultdict, Counter, deque
from pathlib import Path
import copy, json, random, re, subprocess
from apply_immersion_architecture import ROOT, DEFS, prop, encode, pass_t, pass_f
from refine_immersion_architecture import decode

def save(path, entries):
    # Retain exact formatting of unchanged existing objects. Only the benchmark
    # records and appended definitions should appear in the diff.
    raw=path.read_text(encoding='utf-8'); decoder=json.JSONDecoder(); i=raw.index('[')+1
    existing=defaultdict(deque)
    while True:
        while i<len(raw) and (raw[i].isspace() or raw[i]==','):i+=1
        if raw[i]==']':break
        item,end=decoder.raw_decode(raw,i)
        existing[json.dumps(item,sort_keys=True,ensure_ascii=False)].append(raw[i:end])
        i=end
    compact=path.name=='mapgen.json'
    def emit(item):
        key=json.dumps(item,sort_keys=True,ensure_ascii=False)
        if existing[key]:return existing[key].popleft()
        if compact:return json.dumps(item,ensure_ascii=False,separators=(',',':'))
        return json.dumps(item,indent=2,ensure_ascii=False).replace('\n','\n  ')
    path.write_text('[\n'+',\n'.join('  '+emit(e) for e in entries)+'\n]\n',encoding='utf-8')

TOWER='vertical_cataclysm'
LAB='lost_prototypes'
T_PREFIX='ec_vc_residential'
B_PREFIX='ec_lp_blacksite'
PARAM='imm_blacksite_architecture'
# Fixed special-level variant, selected once and persisted by CDDA.
PARAMETER={'type':'string','scope':'overmap_special','default':{'distribution':[['annex',100],['offset',100],['containment',100],['service',100]]}}
VARIANTS=['annex','offset','containment','service']
FLOOR='t_floor'; TILE='t_linoleum_gray'; CONC='t_thconc_floor'; METAL='t_metal_floor'
WALL='t_wall'; CWALL='t_concrete_wall'; GLASS='t_imm_reinforced_glass_lab'
WARM='t_imm_light_warm_room'; CLIN='t_imm_light_clinical_gray'; LABLIGHT='t_imm_light_lab'; EMERG='t_imm_light_emergency'
CARPET='t_carpet_wood_green'
def rect(x0,y0,x1,y1):
    return [(x,y) for y in range(y0,y1+1) for x in range(x0,x1+1)]
def n4(p):
    x,y=p;return [(x+1,y),(x-1,y),(x,y+1),(x,y-1)]
def fid(s):
    id='f_imm_'+s
    assert id in DEFS,id
    return id
def inside_walk(t):
    return (pass_t(t) or t=='t_chaingate_c') and t not in {'t_water_pool','t_water_dp','t_open_air','t_rock','t_elevator'}
class Blueprint:
    """A complete floor in absolute local-building coordinates."""
    def __init__(self,w,h,base,wall=WALL,mask=None):
        self.w=w;self.h=h;self.mask=set(mask or rect(0,0,w-1,h-1));self.t={p:base for p in self.mask};self.f={};self.role={};self.doors=set();self.required=set();self.entries=[];self.wall=wall;self.roomlist=[];self.lights=set()
    def set(self,x,y,t):
        assert (x,y) in self.t,(x,y,t)
        assert t in DEFS,t
        self.t[x,y]=t;self.f.pop((x,y),None)
    def paint(self,b,t,role=None):
        for x,y in rect(*b):
            if (x,y) not in self.mask:continue
            self.set(x,y,t)
            if role:self.role[x,y]=role
    def line(self,x0,y0,x1,y1,t):
        assert x0==x1 or y0==y1
        for x,y in rect(x0,y0,x1,y1):self.set(x,y,t)
    def room(self,b,role,fl=FLOOR,wall=None):
        x0,y0,x1,y1=b;wall=wall or self.wall
        assert x1-x0>=3 and y1-y0>=3,(b,role)
        self.paint(b,fl,role)
        self.line(x0,y0,x1,y0,wall);self.line(x0,y1,x1,y1,wall)
        self.line(x0,y0,x0,y1,wall);self.line(x1,y0,x1,y1,wall)
        self.roomlist.append((b,role))
        return (x0+1,y0+1,x1-1,y1-1)
    def door(self,x,y,t=None):
        self.set(x,y,t or ('t_door_metal_c' if self.wall==CWALL else 't_door_c'));self.doors.add((x,y))
    def window(self,x,y,lab=False):
        self.set(x,y,GLASS if lab else 't_window_domestic')
    def put(self,x,y,name):
        p=x,y
        if p not in self.mask or not inside_walk(self.t[p]) or p in self.doors or p in self.required or p in self.f:return False
        f=name if name.startswith('f_') else fid(name)
        assert f in DEFS,f
        self.f[p]=f
        return True
    def row(self,x,y,n,name,vertical=False):
        for k in range(n):self.put(x+(0 if vertical else k),y+(k if vertical else 0),name)
    def light(self,x,y,t):
        p=(x,y)
        if p in self.t and inside_walk(self.t[p]) and p not in self.required and p not in self.doors and p not in self.f:
            self.set(x,y,t);self.lights.add(p)
    def furnish(self,b,role,style=0):
        """Hand-placed furniture groups; all coordinates are room-local."""
        x0,y0,x1,y1=b;w=x1-x0+1;h=y1-y0+1
        if w<2 or h<2:return
        def at(x,y,f):
            if 0<=x<w and 0<=y<h:self.put(x0+x,y0+y,f)
        def hor(x,y,n,f):
            for k in range(n):at(x+k,y,f)
        def ver(x,y,n,f):
            for k in range(n):at(x,y+k,f)
        cx=w//2;cy=h//2
        sofa=['leather_sofa','modern_sectional','velvet_sectional'][style%3]
        counter=['stone_kitchen_counter','oak_kitchen_counter','steel_kitchen_counter'][style%3]
        bed=['luxury_panel_bed','upholstered_bed','oak_framed_bed'][style%3]
        if role in {'lounge','apartment','lobby','library','penthouse'}:
            # Focal wall / coffee table / two seating sides, with an open approach.
            hor(1,0,max(2,min(w-2,4)),sofa);at(w-1,1,'modern_standing_lamp')
            at(max(1,cx-1),min(h-2,2),'glass_coffee_table')
            if w>=6 and h>=5:
                ver(w-1,3,min(2,h-3),'leather_club_chair')
                hor(max(0,cx-1),h-1,2,'media_console')
                at(0,h-1,'indoor_ficus_planter')
            else:at(w-1,h-1,'television_cabinet')
            if role=='library':
                ver(0,1,max(1,h-3),'display_bookcase')
                at(2,h-1,'wingback_armchair');at(3,h-1,'side_table')
            if role=='lobby':
                # additional seating island with surrounding planters
                hor(max(1,cx-2),max(3,cy),3,'fabric_sofa')
                at(cx,max(3,cy)+2,'round_coffee_table')
                at(max(0,cx-3),cy+2,'indoor_bamboo_planter')
            self.light(x0+cx,y0+cy,WARM)
        elif role in {'kitchen','cafe','dining','breakroom'}:
            at(0,0,'double_door_refrigerator');at(1,0,'double_basin_kitchen_sink')
            hor(2,0,max(0,w-3),counter);at(w-1,0,'electric_range')
            if h>=5 and w>=5:
                if role in {'cafe','dining'}:
                    for yy in range(3,h-1,4):
                        for xx in range(2,w-1,5):
                            at(xx,yy,'round_meeting_table');at(xx-1,yy,'stackable_meeting_chair');at(xx+1,yy,'stackable_meeting_chair')
                else:
                    hor(max(1,cx-1),min(h-2,3),2,'kitchen_island')
                    at(cx,min(h-1,4),'linen_ottoman')
            at(0,h-1,'built_in_dishwasher');self.light(x0+cx,y0+cy,WARM)
        elif role in {'bed','guest','suite'}:
            # Two connected bed tiles, adjacent bedside units, wardrobe/dresser.
            hor(max(1,cx-1),1,2,bed)
            at(max(0,cx-2),1,'compact_nightstand');at(min(w-1,cx+1),1,'compact_nightstand')
            at(w-1,h-1,'bedroom_wardrobe');at(w-2,h-1,'wooden_dresser')
            at(0,0,'large_framed_mirror')
            if h>=6:at(0,h-1,'wooden_dresser');at(1,h-1,'bedroom_wardrobe')
            if w>=7:at(0,h-2,'woven_accent_chair')
            self.light(x0+cx,y0+max(2,cy),WARM)
        elif role in {'bath','wash','decon'}:
            at(0,0,'porcelain_toilet');at(w-1,0,'vanity_basin')
            if role=='decon':
                at(0,h-1,'laboratory_decontamination_shower');at(w-1,h-1,'chemical_emergency_eyewash')
            else:
                at(0,h-1,'glass_shower_cubicle')
                if w>=4:at(1,h-1,'recessed_bathtub')
            self.light(x0+cx,y0+cy,CLIN)
        elif role in {'office','security','reception','control','archive'}:
            d='security_monitoring_station' if role in {'security','control'} else 'executive_walnut_desk'
            if role=='archive':
                ver(0,0,h,'office_filing_unit');ver(w-1,0,h,'display_bookcase');at(cx,h-1,'office_printer_station')
            else:
                at(1,1,d);at(2,1,d);at(1,2,'mesh_office_chair')
                at(2,3,'visitor_chair');at(w-1,0,'office_filing_unit')
                if w>=7 and h>=6:
                    at(w-2,h-2,'white_workstation_desk');at(w-2,h-3,'mesh_office_chair')
                    at(0,h-1,'office_printer_station')
                if role=='reception':
                    hor(max(0,cx-2),min(h-1,3),min(4,w-1),'curved_reception_counter')
            self.light(x0+cx,y0+cy,'t_imm_light_office')
        elif role in {'lab','clinical','specimen','workshop'}:
            # Continuous wall benches and paired island benches, equipment at
            # ends rather than random cabinets in the middle of walkways.
            work='stainless_lab_counter' if role!='workshop' else 'machine_shop_workbench'
            at(0,0,'laboratory_fume_hood' if role!='workshop' else 'precision_lathe')
            for xx in range(1,w):at(xx,0,work)
            at(w-1,1,'sample_freezer_cabinet' if role!='workshop' else 'hydraulic_press')
            equip=['benchtop_centrifuge','chromatography_workstation','electron_microscope_station','gas_chromatography_unit'] if role!='workshop' else ['bench_drill_press','metal_bandsaw','welding_workbench','industrial_tool_board']
            if w>=6 and h>=6:
                for yy in range(3,h-1,4):
                    for xx in range(2,w-2):at(xx,yy,equip[(xx+style)%len(equip)] if xx in (2,w-3) else work)
                    for xx in range(3,w-2,3):at(xx,yy+1,'mesh_office_chair')
            else:at(w-1,h-1,equip[style%len(equip)])
            at(0,h-1,'chemical_emergency_eyewash' if role!='workshop' else 'industrial_tool_cabinet')
            self.light(x0+cx,y0+cy,LABLIGHT)
        elif role in {'containment','test','ward'}:
            at(0,0,'research_monitoring_console');at(w-1,0,'specimen_observation_cabinet')
            if role=='ward':hor(max(0,cx-1),min(h-1,2),2,'adjustable_hospital_bed')
            else:
                at(cx,cy,'containment_pod_housing')
                if w>=5:at(cx-1,cy,'reinforced_sample_chamber')
            at(w-1,h-1,'patient_monitoring_workstation')
            self.light(x0+max(0,cx-1),y0+max(0,cy-1),EMERG)
        elif role in {'utility','storage','mail','parking'}:
            if role=='mail':
                hor(0,0,w,'office_filing_unit');hor(0,h-1,max(1,w-2),'office_filing_unit');at(w-1,h-2,'service_desk')
            elif role=='utility':
                hor(0,0,min(w,3),'electrical_conduit_bank');at(w-1,0,'electrical_control_cabinet')
                at(0,h-1,'commercial_water_heater');at(w-1,h-1,'ventilation_filtration_unit')
                if w>=6 and h>=5:at(cx,cy,'industrial_pump_housing');at(cx+1,cy,'twin_tank_compressor')
            else:
                hor(0,0,w,'industrial_tool_cabinet');at(w-1,h-1,'assembly_workbench')
            self.light(x0+cx,y0+cy,'t_imm_light_industrial')
        elif role in {'gym','recreation'}:
            for xx in range(0,w,3):at(xx,0,'fitness_treadmill');at(xx,min(h-1,3),'rowing_exercise_unit')
            if role=='recreation':at(w-1,h-1,'club_billiard_table');at(0,h-1,'retro_arcade_cabinet')
            if w>=5:at(w-1,1,'oval_framed_mirror')
            self.light(x0+cx,y0+cy,WARM)
        elif role=='conference':
            hor(max(1,cx-2),cy,min(4,w-2),'conference_table')
            for xx in range(max(1,cx-2),min(w-1,cx+2)):
                at(xx,cy-1,'stackable_meeting_chair');at(xx,cy+1,'stackable_meeting_chair')
            at(w-1,0,'office_printer_station');self.light(x0+cx,y0+max(0,cy-2),'t_imm_light_office')
    def roomfit(self,b,role,door,fl=None,style=0,windows=()):
        fl=fl or (TILE if role in {'bath','wash','decon','kitchen','cafe'} else CARPET if role in {'bed','suite','lounge','library','penthouse'} else CONC if self.wall==CWALL else FLOOR)
        r=self.room(b,role,fl)
        if door:self.door(*door)
        for p in windows:self.window(*p,lab=self.wall==CWALL)
        self.furnish(r,role,style)
        return r
    def clear_access(self):
        # Preserve a walkable tile on each side of every door or stair.
        for p in self.doors|self.required:
            self.f.pop(p,None)
            for q in n4(p):
                self.f.pop(q,None)
    def components(self):
        walking={p for p,t in self.t.items() if inside_walk(t) and pass_f(self.f.get(p))}
        seen=set();groups=[]
        for p in sorted(walking):
            if p in seen:continue
            q=[p];seen.add(p)
            for a in q:
                for n in n4(a):
                    if n in walking and n not in seen:seen.add(n);q.append(n)
            groups.append(set(q))
        return groups
    def repair(self):
        """Remove furniture-only obstructions; do not randomly punch walls."""
        self.clear_access()
        # A disconnected walkable room is a blueprint error, not a reason to
        # remove partitions. Only remove furniture that blocks a designed path.
        for b,role in self.roomlist:
            points=set(rect(b[0]+1,b[1]+1,b[2]-1,b[3]-1))
            if not points:continue
            cells={q for q in points if inside_walk(self.t[q]) and pass_f(self.f.get(q))}
            if not cells:continue
            q=[next(iter(cells))];seen=set(q)
            for p in q:
                for a in n4(p):
                    if a in cells and a not in seen:seen.add(a);q.append(a)
            if len(seen)==len(cells):continue
            # Small furniture enclosed pockets are repaired by opening one
            # furniture tile that touches both reachable and isolated ground.
            for p in sorted(points-cells):
                if p in self.f and any(n in seen for n in n4(p)) and any(n in cells-seen for n in n4(p)):
                    del self.f[p];break
    def stairs(self,a,b,z,lo,hi):
        # Every interfloor connection pairs the exact same coordinate. Alternate
        # two stair positions so no tile must be up and down simultaneously.
        up=a if z%2==0 else b;down=b if z%2==0 else a
        if z<hi:self.set(*up,'t_stairs_up');self.required.add(up)
        if z>lo:self.set(*down,'t_stairs_down');self.required.add(down)

def tower_shell(p,z):
    top=3;bottom=44
    p.paint((3,top,44,bottom),TILE,'hall')
    p.line(3,top,44,top,CWALL);p.line(3,bottom,44,bottom,CWALL)
    p.line(3,top,3,bottom,CWALL);p.line(44,top,44,bottom,CWALL)
    for x in range(6,43,5):
        p.window(x,top);p.window(x,bottom)
    for y in range(6,43,5):
        p.window(3,y);p.window(44,y)
    if z==0:
        p.paint((0,45,47,47),'t_sidewalk','exterior')
        for x in (1,46):
            for y in (5,20,36):p.put(x,y,'garden_planter_box')
def tower_core(p,cx,cy,z,lo,hi):
    # Adjacent elevator bank with two enclosed stairwells, fixed across z.
    for xmin,xmax in [(cx-6,cx-2),(cx+2,cx+6)]:
        p.room((xmin,cy-4,xmax,cy+2),'stairs',CONC,CWALL)
        p.door((xmin+xmax)//2,cy+2,'t_door_metal_c')
    p.room((cx-2,cy-4,cx+2,cy+1),'elevator',CONC,CWALL)
    for x in range(cx-1,cx+2):
        for y in range(cy-3,cy):p.set(x,y,'t_elevator')
        p.door(x,cy+1,'t_door_metal_c')
    p.stairs((cx-4,cy-1),(cx+4,cy-1),z,lo,hi)
    p.light(cx,cy+3,WARM)

def suite(p,b,entry,style,large=False):
    """A real apartment entry, shared living/dining room, private bed & bath."""
    x0,y0,x1,y1=b;w=x1-x0;h=y1-y0
    # Shared internal wall across width; bedroom and bathroom away from entry.
    p.room(b,'apartment',FLOOR)
    # Entry from inner hallway at midpoint of living side.
    up=entry[1]<=y0+h//2
    div=y0+h//2+(1 if large else 0)
    if up:
        living=(x0+1,y0+1,x1-1,div-1);bedblock=(x0,div,x1,y1)
    else:
        living=(x0+1,div+1,x1-1,y1-1);bedblock=(x0,y0,x1,div)
    a,b0,c,d=living
    # Dedicated kitchen wall with appliance sequence, compact dining group,
    # and separate sitting area. Kitchen fixtures never compete with seats.
    kitchen_y=b0 if up else d
    for i,f in enumerate(['brushed_steel_refrigerator','porcelain_kitchen_sink',
                          'stone_kitchen_counter','electric_range','built_in_dishwasher']):
        if a+i<=c:p.put(a+i,kitchen_y,f)
    living_y=d if up else b0
    p.row(a+1,living_y,min(3,c-a-1),['leather_sofa','modern_sectional','velvet_sectional'][style%3])
    toward=-1 if up else 1
    p.put(a+2,living_y+toward*2,'glass_coffee_table')
    p.put(a,living_y+toward*2,'leather_club_chair')
    p.put(a+2,living_y+toward*3,'media_console')
    if c-a>=6:
        dy=(b0+d)//2
        p.put(c-2,dy,'round_meeting_table')
        p.put(c-3,dy,'visitor_chair');p.put(c-2,dy+1,'visitor_chair')
        p.put(c,kitchen_y,'indoor_ficus_planter')
    p.light((a+c)//2,(b0+d)//2,WARM)
    p.door(*entry,'t_door_locked' if style%4==3 else 't_door_c')
    bx0,by0,bx1,by1=bedblock;split=bx1-max(4,(bx1-bx0)//3);bath=(split,by0,bx1,by1)
    # Door from living room to bedroom and a separate en suite bathroom.
    bedroom=(bx0,by0,split,by1);p.roomfit(bedroom,'bed',((bx0+split)//2,div),CARPET,style)
    p.roomfit(bath,'bath',(split,(by0+by1)//2),TILE,style)
    # External windows are imposed after room partitioning.
    for xx in range(bx0+2,bx1,5):
        if by0==3:p.window(xx,by0)
        if by1==44:p.window(xx,by1)
    for yy in range(y0+2,y1,5):
        if x0==3:p.window(x0,yy)
        if x1==44:p.window(x1,yy)

def tower_floor(v,z,hi):
    lo=-2
    p=Blueprint(48,48,'t_grass' if z==0 else 't_rock' if z<0 else 't_open_air')
    # Different lobby/wing widths and core offsets, not merely rotations.
    left,right,cx,cy=[(15,32,23,16),(18,34,26,18),(13,30,21,26)][v]
    tower_shell(p,z)
    if z==hi:
        p.paint((3,3,44,44),'t_flat_roof','roof')
        for x in range(3,45):p.set(x,3,'t_metal_railing');p.set(x,44,'t_metal_railing')
        for y in range(4,44):p.set(3,y,'t_metal_railing');p.set(44,y,'t_metal_railing')
        tower_core(p,cx,cy,z,lo,hi)
        # Rooftop maintenance enclosure and a planted seating terrace.
        p.roomfit((6,6,16,13),'utility',(11,13),CONC,v)
        p.put(19,8,'f_ec_vc_hvac')
        p.paint((30,30,40,40),'t_floor','terrace')
        for x in range(31,40,3):p.put(x,31,'garden_planter_box');p.put(x,39,'slatted_park_bench')
        p.put(35,35,'picnic_table');p.put(34,35,'poolside_deckchair')
        p.repair();return p
    if z==-2:
        p.roomfit((3,3,left,20),'utility',(left,15),CONC,v)
        p.roomfit((3,20,left,44),'workshop',(left,30),CONC,v)
        p.roomfit((right,3,44,22),'storage',(right,12),CONC,v)
        p.roomfit((right,22,44,44),'utility',(right,32),CONC,v)
    elif z==-1:
        p.paint((4,4,43,43),'t_pavement','parking')
        p.roomfit((3,3,left,11),'utility',(left,7),CONC,v)
        p.roomfit((right,3,44,11),'security',(right,7),CONC,v)
        # Striped parking stalls along both edges, two drive aisles.
        for x in (5,10,36,41):
            for y in range(14,42):p.set(x,y,'t_pavement_y')
        p.put(6,12,'checkpoint_road_barrier');p.put(38,12,'industrial_tool_cabinet')
    elif z==0:
        # Public ground floor: open reception spine, fitness/library/cafe on
        # one wing, services and management on the opposite side.
        for b,r,d in [((3,3,left,16),'gym',(left,10)),((3,16,left,29),'library',(left,24)),((3,29,left,44),'cafe',(left,36)),((right,3,44,13),'utility',(right,8)),((right,13,44,21),'wash',(right,17)),((right,21,44,30),'security',(right,25)),((right,30,44,37),'mail',(right,34)),((right,37,44,44),'office',(right,40))]:
            p.roomfit(b,r,d,style=v)
        # Ancillary rooms on the north end: package storage and management.
        if cy>=16:
            p.roomfit((left+3,3,right-3,cy-6),'conference' if v==0 else 'office',((left+right)//2,cy-6),CARPET,v)
        # A compact café service kitchen behind the public dining area.
        if left>=15:
            p.roomfit((3,29,10,35),'kitchen',(10,32),TILE,v)
        p.paint((left+1,cy+4,right-1,43),TILE,'lobby')
        # Reception desk faces the entry, flanked by greenery and a seating island.
        p.row(cx-2,cy+6,5,'curved_reception_counter');p.put(cx-2,cy+5,'reception_workstation');p.put(cx+2,cy+5,'mesh_office_chair')
        for x in (left+2,right-2):
            p.put(x,cy+7,'indoor_ficus_planter');p.put(x,38,'indoor_bamboo_planter')
        p.row(cx-2,36,4,'velvet_sectional');p.row(cx-2,40,4,'leather_sofa')
        p.row(cx-1,38,2,'glass_coffee_table');p.put(cx-4,38,'leather_club_chair');p.put(cx+4,38,'wingback_armchair')
        for x in (cx-1,cx,cx+1):p.door(x,44,'t_door_glass_c')
        # More than one seating group, leaving a clear central approach.
        for y in (cy+10,cy+14):
            if y<35:
                p.put(left+2,y,'wingback_armchair');p.put(left+3,y,'side_table')
                p.put(right-2,y,'leather_club_chair');p.put(right-3,y,'round_coffee_table')
        p.light(cx,30,WARM);p.light(cx,42,WARM)
    elif z==1:
        for b,r,d in [((3,3,left,20),'gym',(left,13)),((3,20,left,31),'wash',(left,24)),((3,31,left,44),'recreation',(left,36)),((right,3,44,17),'recreation',(right,9)),((right,17,44,27),'library',(right,23)),((right,27,44,35),'wash',(right,31)),((right,35,44,44),'cafe',(right,40))]:
            p.roomfit(b,r,d,style=v)
        # Pool only in the broad amenity variant; other variants use a games
        # lounge or group seating, not a repeated apartment floor.
        if v==0:
            p.paint((left+3,30,right-3,39),'t_water_pool','pool')
            for x in range(left+3,right-2,3):p.put(x,41,'poolside_deckchair')
            p.roomlist.append(((left+1,27,right-1,43),'pool_deck'))
        else:
            p.furnish((left+2,31,right-2,42),'lounge',v)
            p.put(cx,39,'club_billiard_table')
    else:
        # Four complete units; uppermost floors are two larger units and a
        # private lounge. Split varies by building variant and floor.
        split=[24,20,27][v]+(z%2)
        for x0,x1,side in [(3,left,left),(right,44,right)]:
            for y0,y1,entry_y in [(3,split,split-4),(split,44,split+4)]:
                suite(p,(x0,y0,x1,y1),(side,entry_y),v+z+(side==right),z==hi-1)
        # Additional end rooms form a genuine hall loop around the core with
        # different usable space at north/south on every floor.
        if cy>=18:
            p.roomfit((left+3,3,right-3,cy-7),'office' if v==1 else 'library',((left+right)//2,cy-7),style=v)
        if cy<=20:
            p.roomfit((left+2,cy+6,right-2,cy+13),'lounge' if z==hi-1 else 'suite',((left+right)//2,cy+6),style=v+z)
        p.roomfit((left+2,37,right-2,44),'utility' if z%2 else 'bath',((left+right)//2,37),style=v)
    # The corridor remains open around the core; stair rooms are never buried
    # inside apartments. Existing emergency fixture retained in each floor.
    tower_core(p,cx,cy,z,lo,hi)
    if z>=0:
        for q in [(left+1,max(6,cy-6)),(left+2,cy+3),(right-2,cy+3),(left+2,35)]:
            if all(n not in p.doors|p.required for n in n4(q)) and p.put(*q,'f_ec_vc_emergency_cabinet'):break
        else:raise ValueError('No emergency cabinet location')
    for x in range(6,43,5):
        for y in (3,44):
            if z>=0 and p.t[x,y] in (WALL,CWALL):p.window(x,y)
    for y in range(6,43,5):
        for x in (3,44):
            if z>=0 and p.t[x,y] in (WALL,CWALL):p.window(x,y)
    if z<0:
        for q,t in list(p.t.items()):
            if t=='t_window_domestic':p.set(*q,CWALL)
    p.repair();return p

def black_core(p,v,z,lo=-2,hi=4):
    # Horizontal service spine on the northern half of every level. The
    # elevator doors face the south cross-corridor, stairs are fire-separated.
    cx=[24,27,22,28][v];cy=10
    for xmin,xmax in [(cx-7,cx-3),(cx+3,cx+7)]:
        p.room((xmin,5,xmax,15),'stairs',CONC,CWALL);p.door((xmin+xmax)//2,15)
    p.room((cx-3,5,cx+3,14),'elevator',METAL,CWALL)
    for x in range(cx-2,cx+3):
        for y in range(6,12):p.set(x,y,'t_elevator')
    for x in (cx-1,cx,cx+1):p.door(x,14)
    p.stairs((cx-5,10),(cx+5,10),z,lo,hi)
    p.light(cx,16,LABLIGHT)

def black_floor(v,z):
    # Existing two underground footprints form a logical utility bar and L
    # containment wing. Ground covers the full compound; upper research
    # building is 2x2 OMTs with roof over the adjacent service annex.
    coords={-2:[(0,0),(1,0)],-1:[(0,0),(1,0),(2,0),(0,1),(1,1)],0:[(x,y) for y in range(3) for x in range(3)]}
    if z>0:coords[z]=[(x,y) for y in range(2) for x in range(2)]
    mask=[(x+cx*24,y+cy*24) for cx,cy in coords[z] for x,y in rect(0,0,23,23)]
    w=max(x for x,y in mask)+1;h=max(y for x,y in mask)+1
    p=Blueprint(w,h,'t_rock' if z<0 else 't_grass' if z==0 else 't_open_air',CWALL,mask)
    # Main building sits over the same shaft positions as the containment and
    # utilities below. A fenced paved compound (rather than repeated boxes).
    if z==0:
        p.paint((1,1,70,70),'t_pavement','yard')
        for x in range(1,71):p.set(x,1,'t_chainfence');p.set(x,70,'t_chainfence')
        for y in range(2,70):p.set(1,y,'t_chainfence');p.set(70,y,'t_chainfence')
        for x in range(28,35):p.door(x,70,'t_chaingate_c')
        p.roomfit((3,53,13,65),'security',(13,60),CONC,v)
        p.roomfit((54,55,68,65),'workshop',(54,60),CONC,v)
        for x in (20,24,39,43):
            for y in range(57,67):p.set(x,y,'t_pavement_y')
        p.put(26,65,'checkpoint_road_barrier');p.put(37,65,'checkpoint_road_barrier')
        p.put(27,62,'security_divider_barricade');p.put(36,62,'security_divider_barricade')
        # Single connected annex with inner logistics and inspection suite.
        p.roomfit((48,4,67,21),'workshop',(48,12),CONC,v)
        p.roomfit((48,21,67,38),'storage',(48,28),CONC,v)
        p.roomfit((48,38,67,51),'decon',(48,43),CONC,v)
        p.door(57,21);p.door(57,38);p.door(58,51)
    if z==-2:
        p.room((2,2,45,21),'utilities',CONC,CWALL)
        # Long power/ventilation hall connected along south service corridor.
        left=[12,15,11,16][v];right=[36,38,34,40][v]
        p.roomfit((2,2,left,17),'utility',(left,12),CONC,v)
        p.roomfit((right,2,45,17),'workshop',(right,11),CONC,v)
        p.roomfit((2,17,15,21),'storage',(10,17),CONC,v)
        p.roomfit((32,17,45,21),'storage',(32,19),CONC,v)
        for x in range(17,31,4):p.put(x,19,'electrical_control_cabinet')
        black_core(p,v,z);p.repair();return p
    if z==4:
        p.paint((3,3,44,44),'t_flat_roof','roof')
        p.line(3,3,44,3,'t_metal_railing');p.line(3,44,44,44,'t_metal_railing')
        p.line(3,4,3,43,'t_metal_railing');p.line(44,4,44,43,'t_metal_railing')
        p.roomfit((5,22,17,36),'utility',(17,30),CONC,v)
        for x in (29,34,39):p.put(x,30,'building_air_conditioning_unit')
        black_core(p,v,z);p.repair();return p
    # Whole primary building, with an offset circulation spine by variant.
    p.room((3,3,44,44),'hall',CONC,CWALL)
    left,right=[(14,34),(17,36),(12,33),(19,38)][v]
    # Main north side rooms avoid stair core; lower wings vary by occupancy.
    if z==0:
        p.roomfit((3,3,left,15),'conference',(left,12),CONC,v)
        p.roomfit((3,15,left,27),'security',(left,20),CONC,v)
        p.roomfit((3,27,left,44),'control',(left,32),CONC,v)
        p.roomfit((right,3,44,17),'office',(right,13),CONC,v)
        p.roomfit((right,17,44,29),'archive',(right,22),CONC,v)
        p.roomfit((right,29,44,44),'office',(right,33),CONC,v)
        # Reception, access checkpoint and turnstile lanes. No open domestic
        # seating area: secure access desks and inspection lanes instead.
        p.row(21,26,7,'checkpoint_counter')
        p.put(21,25,'security_monitoring_station');p.put(26,25,'mesh_office_chair')
        p.row(20,35,2,'walk_through_metal_detector');p.row(27,35,2,'walk_through_metal_detector')
        p.put(17,36,'security_divider_barricade');p.put(31,36,'security_divider_barricade')
        for x in range(23,27):p.door(x,44,'t_door_metal_c')
        # Passage from primary controlled corridor to annex.
        p.paint((44,26,48,30),CONC,'hall')
        p.door(44,28);p.door(48,28)
        for y in (26,30):p.line(44,y,48,y,CWALL)
        # Inspection rooms on either side of the controlled approach.
        # An offset central corridor links the yard to the main research wing.
        if right-left>=16:
            p.roomfit((left+3,30,left+8,43),'decon',(left+8,38),CONC,v)
            p.roomfit((right-8,30,right-3,43),'security',(right-8,40),CONC,v)
        p.light(24,39,LABLIGHT)
    elif z==-1:
        # Central sealed specimen chamber, continuous observation gallery,
        # cell row and decontamination. Layout differs radically from tower.
        p.roomfit((3,3,left,15),'decon',(left,12),CONC,v)
        p.roomfit((right,3,44,15),'clinical',(right,12),CONC,v)
        # Containment annex in L-shaped eastern extension.
        p.room((44,2,69,21),'containment_annex',CONC,CWALL)
        p.door(44,12)
        p.roomfit((48,3,58,21),'test',(48,12),CONC,v)
        p.roomfit((58,3,69,21),'lab',(58,12),CONC,v)
        p.door(44,12)
        # Individual cells along a staggered narrow corridor, glass fronts.
        for y in range(17,42,6):
            b=(3,y,left-2,min(y+6,44))
            if b[3]-b[1]<3:continue
            p.roomfit(b,'ward',(left-2,y+2),CONC,v)
            for wy in range(y+1,min(y+5,44)):
                if wy!=y+2:p.window(left-2,wy,True)
        # One dominant specimen vault with glass observation wall. Variant C
        # expands its chamber; D has twin test bays rather than a suite grid.
        x0=left+3;x1=right-2;y0=20+(v%2)*2;y1=32+v%2
        if x1-x0<8:x1=x0+8
        p.room((x0,y0,x1,y1),'containment',CONC,CWALL)
        for x in range(x0+1,x1):
            p.window(x,y0,True);p.window(x,y1,True)
        p.door(x1,(y0+y1)//2,'t_door_metal_locked')
        p.furnish((x0+1,y0+1,x1-1,y1-1),'containment',v)
        p.row(x0+1,y1+2,x1-x0-1,'research_monitoring_console')
        for x in range(x0+2,x1,3):p.put(x,y1+3,'mesh_office_chair')
        p.light((x0+x1)//2,y0-2,EMERG);p.light((x0+x1)//2,y1+4,EMERG)
        p.roomfit((right,16,44,29),'test',(right,22),CONC,v)
        p.roomfit((right,29,44,44),'specimen',(right,36),CONC,v)
    elif z==1:
        # General research: long continuous laboratory benches around the
        # sample handling corridor. Bench rooms have doors to service spine.
        p.roomfit((3,3,left,18),'lab',(left,13),CONC,v)
        p.roomfit((3,18,left,31),'specimen',(left,24),CONC,v)
        p.roomfit((3,31,left,44),'lab',(left,38),CONC,v+1)
        p.roomfit((right,3,44,19),'lab',(right,12),CONC,v+1)
        p.roomfit((right,19,44,31),'clinical',(right,24),CONC,v)
        p.roomfit((right,31,44,44),'decon',(right,38),CONC,v)
        p.roomfit((left+3,25,right-3,39),'lab',((left+right)//2,25),CONC,v+1,windows=[(left+3,30),(right-3,30)])
    elif z==2:
        for b,r,d in [((3,3,left,20),'clinical',(left,15)),((3,20,left,33),'test',(left,26)),((3,33,left,44),'ward',(left,39)),((right,3,44,15),'workshop',(right,10)),((right,15,44,30),'lab',(right,22)),((right,30,44,44),'specimen',(right,38))]:
            p.roomfit(b,r,d,CONC,v+1)
        # Emergency shut-off and glass-walled testing bay, accessible via
        # airlock corridor.
        p.roomfit((left+3,24,right-3,38),'test',((left+right)//2,24),CONC,v,windows=[(left+3,30),(right-3,30)])
    else:
        for b,r,d in [((3,3,left,19),'office',(left,15)),((3,19,left,31),'conference',(left,25)),((3,31,left,44),'archive',(left,38)),((right,3,44,19),'control',(right,12)),((right,19,44,31),'archive',(right,25)),((right,31,44,44),'breakroom',(right,38))]:
            p.roomfit(b,r,d,CONC,v)
        p.roomfit((left+3,26,right-3,40),'conference',((left+right)//2,26),CONC,v)
    # Research support spaces along the large outer wings. These are real
    # subrooms with separate access rather than repeat-filled boxes.
    if z==1 and left>=14:
        p.roomfit((3,3,9,10),'decon',(9,7),CONC,v)
    if z==2 and right<=36:
        p.roomfit((38,3,44,9),'utility',(38,7),CONC,v)
    if z==3 and left>=14:
        p.roomfit((3,19,10,25),'office',(10,22),CONC,v)
    black_core(p,v,z)
    if z>=0:
        # Reinforced glazing at selected observation positions, not full
        # domestic façades. Keep the building envelope supported.
        for x in range(6,43,7):
            if p.t[x,3]==CWALL:p.window(x,3,True)
    p.repair();return p

def source_records(entries):
    """Store gameplay records in floor coordinates, keeping their payloads."""
    result=[]
    for cx,cy,obj in entries:
        for k,ls in obj.items():
            if not k.startswith('place_') or not isinstance(ls,list):continue
            for a in ls:
                if not isinstance(a,dict) or 'x' not in a or 'y' not in a:continue
                c=copy.deepcopy(a)
                a0=(a['x'][0] if isinstance(a['x'],list) else a['x'])+cx*24
                a1=(a['y'][0] if isinstance(a['y'],list) else a['y'])+cy*24
                result.append((k,c,(a0,a1)))
    return result
def loot_roles(key):
    if key.startswith('ec_lp_'):return {'containment','archive','test','specimen','utility','lab','storage'}
    if any(s in key for s in ('bed','dresser','clothing','livingroom','homebooks','magazine')):return {'bed','suite','apartment','lounge','library','penthouse'}
    if any(s in key for s in ('fridge','food','kitchen','canned')):return {'kitchen','cafe','breakroom','apartment','dining'}
    if any(s in key for s in ('office','electronics','office_desk')):return {'office','security','control','reception','archive','lab'}
    if any(s in key for s in ('hospital','lab','glassware')):return {'lab','clinical','specimen','test','ward','containment'}
    if any(s in key for s in ('tools','cleaning','clutter')):return {'utility','storage','workshop','wash','decon','mail'}
    return set()
def assign(p,records,rng):
    """Rehome old records by room purpose; preserve every chance/group/ID."""
    p.clear_access()
    cells=[q for q,t in p.t.items() if inside_walk(t) and 'door' not in t and q not in p.required]
    walk=[q for q in cells if pass_f(p.f.get(q))]
    interiors=[q for q in walk if p.role.get(q) not in {'exterior','yard',None,'roof','parking'}]
    if not interiors:interiors=walk
    used=Counter();out=defaultdict(lambda:defaultdict(list))
    for k,a,old in records:
        if k=='place_monster':
            key=a.get('group',a.get('monster',''));roles={'containment','test','ward','specimen','lab'} if 'ec_lp' in key else set()
            choices=[q for q in interiors if not roles or p.role.get(q) in roles] or interiors
        elif k=='place_npcs':
            choices=[q for q in interiors if p.role.get(q) in {'office','bed','suite','security','apartment'}] or interiors
        elif k=='place_toilets':
            choices=[q for q,f in p.f.items() if 'toilet' in f] or interiors
        elif k in {'place_items','place_loot'}:
            key=a.get('item',a.get('group',''));roles=loot_roles(key)
            # Prefer appropriate furniture in the correct room; items may be
            # placed on impassable tables/containers by mapgen.
            choices=[q for q in cells if q in p.f and (not roles or p.role.get(q) in roles)]
            if not choices:choices=[q for q in interiors if not roles or p.role.get(q) in roles] or interiors
        elif k=='place_signs':choices=[q for q in walk if p.role.get(q) in {'hall','lobby','yard'}] or walk
        else:choices=interiors
        if not choices:raise ValueError((k,a,old))
        q=min(choices,key=lambda q:(used[(k,q)]*200+abs(q[0]-old[0])+abs(q[1]-old[1]),rng.random()))
        used[(k,q)]+=1
        cx,cy=q[0]//24,q[1]//24
        a['x'],a['y']=q[0]%24,q[1]%24
        out[cx,cy][k].append(a)
    return out

def slice_plan(p,records,seed=0):
    placements=assign(p,records,random.Random(seed));out={}
    for cx,cy in sorted({(x//24,y//24) for x,y in p.mask}):
        T={(x,y):p.t[x+cx*24,y+cy*24] for x,y in rect(0,0,23,23)}
        F={(x,y):p.f[x+cx*24,y+cy*24] for x,y in rect(0,0,23,23) if (x+cx*24,y+cy*24) in p.f}
        obj={'fill_ter':'t_rock' if all(t=='t_rock' for t in T.values()) else 't_floor'}
        encode(T,F,24,24,obj);obj.update(placements[cx,cy]);out[cx,cy]=obj
    return out

def source_by_floor(entries,prefix,regex):
    groups=defaultdict(lambda:defaultdict(list))
    for e in entries:
        m=re.fullmatch(regex,str(e.get('om_terrain','')))
        if m:
            groups[m.group(1)][(int(m.group(2)),int(m.group(3)),m.group(4))].append(e)
    return groups

def build_tower():
    path=ROOT/'data/mods'/TOWER
    maps=json.loads((path/'mapgen.json').read_text(encoding='utf-8'));defs=json.loads((path/'overmap_terrain.json').read_text(encoding='utf-8'));specials=json.loads((path/'city_buildings.json').read_text(encoding='utf-8'))
    # Preserve established above-ground heights, add two functional basement
    # levels per existing special. No new surface occurrences or rarity.
    for v in range(3):
        pref=f'{T_PREFIX}_v{v+1}';special=next(s for s in specials if s['id']==pref)
        hi=max(a['point'][2] for a in special['overmaps'])
        if any(a['point'][2]<0 for a in special['overmaps']):raise ValueError('Already generated: restore the pre-benchmark inputs before rebuilding')
        for d in defs:
            if d['id'].startswith(pref+'_') and d['id'].endswith('_z0'):
                d['flags']=list(dict.fromkeys(d.get('flags',[])+['KNOWN_UP','KNOWN_DOWN']))
        for z in range(-2,hi+1):
            old=[e for e in maps if re.fullmatch(pref+r'_\d+_\d+_z'+str(z),str(e.get('om_terrain')))]
            oldentries=[(int(e['om_terrain'].split('_')[-3]),int(e['om_terrain'].split('_')[-2]),e['object']) for e in old]
            p=tower_floor(v,z,hi)
            records=source_records(oldentries)
            # Preserve two new occupied basement encounters without changing
            # the existing floors' chances. No unique loot is duplicated.
            if z<0:
                records=[('place_monster',{'monster':'mon_zombie','chance':100,'one_or_none':True,'x':0,'y':0},(12,15)),('place_items',{'item':'tools_common_small','chance':35,'x':0,'y':0},(10,10))]
            chunks=slice_plan(p,records,12345+v*100+z)
            for (cx,cy),o in chunks.items():
                id=f'{pref}_{cx}_{cy}_z{z}' if z>=0 else f'{pref}_{cx}_{cy}_b{-z}'
                if any(e.get('om_terrain')==id for e in maps):
                    next(e for e in maps if e.get('om_terrain')==id)['object']=o
                else:
                    maps.append({'type':'mapgen','method':'json','om_terrain':id,'object':o})
                    defs.append({'type':'overmap_terrain','id':id,'name':f'luxury residential tower basement {-z}','vision_levels':'underground_dirt','sym':'B','color':'dark_gray','see_cost':'full_high','flags':['RISK_HIGH','KNOWN_UP']+(['KNOWN_DOWN'] if z==-1 else [])})
                    special['overmaps'].append({'point':[cx,cy,z],'overmap':id+'_north','locations':['subterranean_empty']})
    save(path/'mapgen.json',maps);save(path/'overmap_terrain.json',defs);save(path/'city_buildings.json',specials)

def build_blacksite():
    path=ROOT/'data/mods'/LAB
    maps=json.loads((path/'mapgen.json').read_text(encoding='utf-8'));defs=json.loads((path/'overmap_terrain.json').read_text(encoding='utf-8'));specials=json.loads((path/'overmap_special.json').read_text(encoding='utf-8'))
    sp=next(s for s in specials if s['id']==B_PREFIX)
    for d in defs:
        if d['id'].startswith(B_PREFIX+'_') and d['id'].endswith('_g') and int(d['id'].split('_')[-3])<2 and int(d['id'].split('_')[-2])<2:
            d['flags']=list(dict.fromkeys(d.get('flags',[])+['KNOWN_UP']))
    prior=defaultdict(list)
    for e in maps:
        k=e.get('om_terrain')
        if isinstance(k,str) and k.startswith(B_PREFIX+'_'):prior[k].append(e)
    maps=[e for e in maps if not (isinstance(e.get('om_terrain'),str) and e['om_terrain'].startswith(B_PREFIX+'_'))]
    for z in range(-2,5):
        opts=[]
        for v in range(4):
            p=black_floor(v,z)
            suffix='b'+str(-z) if z<0 else 'g' if z==0 else 'z'+str(z)
            entries=[]
            for cx,cy in sorted({(x//24,y//24) for x,y in p.mask}):
                id=f'{B_PREFIX}_{cx}_{cy}_{suffix}'
                if id in prior:entries.append((cx,cy,prior[id][v%len(prior[id])]['object']))
            rec=source_records(entries)
            if z in (1,2,3):
                for q in range(3+z):
                    rec.append(('place_monster',{'monster':'mon_zombie_scientist' if q%2 else 'mon_zombie_hazmat','chance':90,'one_or_none':True,'x':0,'y':0},(5+q*5,24)))
                rec.append(('place_items',{'item':'hospital_lab' if z!=3 else 'office','chance':30,'x':0,'y':0},(7,27)))
            opts.append(slice_plan(p,rec,23456+v*100+z))
        for cx,cy in opts[0]:
            id=f'{B_PREFIX}_{cx}_{cy}_{suffix}'
            if id not in prior:
                name=f'Blacksite Research Annex / '+('roof' if z==4 else f'research level {z+1}')
                defs.append({'type':'overmap_terrain','id':id,'name':name,'vision_levels':'roof_or_air' if z==4 else 'isolated_building','sym':'F','color':'dark_gray','see_cost':'high','flags':['NO_ROTATE','RISK_EXTREME','KNOWN_DOWN']+(['KNOWN_UP'] if z!=4 else [])})
                sp['overmaps'].append({'point':[cx,cy,z],'overmap':id,'locations':['open_air']})
            cases={s:f'{id}_architecture_{s}' for s in VARIANTS}
            # A single special-scope parameter for EVERY OMT, including new
            # above-ground rooms and both underground floors.
            select={'switch':{'param':PARAM,'fallback':VARIANTS[0]},'cases':cases,'default':cases[VARIANTS[0]]}
            maps.append({'type':'mapgen','method':'json','om_terrain':id,'object':{'fill_ter':'t_rock' if z<0 else 't_open_air' if z>0 else 't_pavement','parameters':{PARAM:PARAMETER},'place_nested':[{'chunks':[select],'x':0,'y':0}]}})
            for v,s in enumerate(VARIANTS):
                obj=opts[v][cx,cy];obj.pop('fill_ter');obj['mapgensize']=[24,24]
                maps.append({'type':'mapgen','nested_mapgen_id':cases[s],'method':'json','object':obj})
    save(path/'mapgen.json',maps);save(path/'overmap_terrain.json',defs);save(path/'overmap_special.json',specials)
def floor_data(mod):
    path=ROOT/'data/mods'/mod
    entries=json.loads((path/'mapgen.json').read_text(encoding='utf-8'))
    by_id={e['om_terrain']:e['object'] for e in entries if isinstance(e.get('om_terrain'),str)}
    nests={e['nested_mapgen_id']:e['object'] for e in entries if isinstance(e.get('nested_mapgen_id'),str)}
    specials=json.loads((path/('city_buildings.json' if mod==TOWER else 'overmap_special.json')).read_text(encoding='utf-8'))
    for s in specials:
        if not s['id'].startswith(T_PREFIX if mod==TOWER else B_PREFIX):continue
        for variant in (VARIANTS if mod==LAB else [s['id'].split('_')[-1]]):
            levels={}
            for e in s['overmaps']:
                k=e.get('overmap','').removesuffix('_north')
                if k not in by_id:continue
                x,y,z=e['point'];o=by_id[k]
                if mod==LAB:
                    selector=o['place_nested'][0]['chunks'][0]
                    o=nests[selector['cases'].get(variant,selector['default'])]
                levels.setdefault(z,{})[x,y]=o
            for z,l in sorted(levels.items()):yield mod,variant,z,l

if __name__=='__main__':
    build_tower();build_blacksite()
