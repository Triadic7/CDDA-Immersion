#!/usr/bin/env python3
"""Compile complete overmap floors before encoding their 24-cell mapgen objects.

The authored programs below describe occupancies rather than random furniture
categories. Existing shells, water, roof, stairs and special mechanics are
constraints; partitions inside the shell are regenerated in world coordinates.
"""
import argparse
import collections
import copy
import hashlib
import json
import random
import re
from apply_immersion_architecture import ROOT, MODS, ROOMS, DEFS, encode, indoor, pass_t, pass_f, comps, walk, neighbors, bounds
from refine_immersion_architecture import decode, save

ROOM = {r['id']:r for r in ROOMS}
MAJOR = {'vertical_cataclysm','megastructures','lost_prototypes','aquatic_expansion'}
# Ordered programs: primary occupancy, its support, employee/service rooms.
PROGRAMS = {
 'residential': 'family_living_room family_kitchen family_dining_room luxury_bedroom ensuite guest_bedroom laundry_room home_office',
 'hotel': 'hotel_lobby guest_suite ensuite guest_bedroom compact_washroom laundry_room staff_lounge',
 'medical': 'emergency_triage examination_room patient_ward compact_washroom sterile_processing operating_theatre recovery_ward staff_lounge',
 'corporate': 'reception open_plan_office boardroom corner_office print_room records_archive staff_lounge public_washroom',
 'parking': 'vehicle_checkpoint guard_office maintenance_alcove public_washroom',
 'garden': 'conservatory garden_supply_room courtyard_seating staff_lounge compact_washroom',
 'factory': 'automobile_assembly inspection_workshop toolroom metal_fabrication receiving_and_dispatch electrical_distribution locker_changing_room staff_lounge',
 'industrial': 'machine_shop receiving_and_dispatch pump_service tool_crib power_control locker_changing_room staff_lounge',
 'harbor': 'marine_engine_bay dockside_repair receiving_and_dispatch navigation_bridge tool_crib crew_mess public_washroom',
 'lab': 'wet_chemistry_lab specimen_preparation biological_safety_lab observation_room prototype_containment decontamination_suite cold_specimen_archive security_operations staff_lounge',
 'security': 'entrance_checkpoint security_operations inspection_room armory_support emergency_command communal_sleeping_quarters public_washroom',
 'shelter': 'communal_sleeping_quarters communal_kitchen survivor_meeting_room improvised_clinic compact_washroom food_storage_pantry',
 'public': 'public_waiting_hall ticket_hall customer_services cafe_seating public_washroom staff_lounge maintenance_alcove',
 'retail': 'department_store supermarket_checkout receiving_and_dispatch customer_services public_washroom staff_lounge',
 'dining': 'restaurant_dining commercial_hot_line cold_preparation food_storage_pantry public_washroom staff_lounge',
 'laundry': 'laundry_room customer_services public_washroom janitorial_closet',
 'workshop': 'motor_repair toolroom inspection_workshop receiving_and_dispatch compact_washroom',
 'archive': 'records_archive open_plan_office print_room staff_lounge compact_washroom',
 'recreation': 'gym modern_arcade billiards_club public_waiting_hall public_washroom staff_lounge',
}
def program(mod, name, z):
    if mod=='lost_prototypes':
        return 'shelter' if 'shelter' in name else 'security' if 'convoy' in name else 'lab'
    if mod=='aquatic_expansion':return 'harbor'
    if mod in {'modern_homes','better_interiors'} or any(x in name for x in ('residential','apartments','cottage','ranch','courtyard','two_story')):return 'residential'
    if 'hotel' in name or 'motel' in name:return 'hotel'
    if any(x in name for x in ('medical','hospital','clinic','relief')):return 'medical'
    if any(x in name for x in ('corporate','office','skyscraper','satellite','mixed')):return 'corporate' if z!=0 or 'mixed' not in name else 'retail'
    if 'parking' in name:return 'parking'
    if 'garden' in name or 'woodland' in name:return 'garden'
    if 'auto_v' in name:return 'factory'
    if any(x in name for x in ('hydro','pump','recycling','depot','treatment','cold','mine','service','storm')):return 'industrial'
    if any(x in name for x in ('checkpoint','military','airlift','quarantine')):return 'security'
    if any(x in name for x in ('refugee','camp','distribution','regional','civil','root')):return 'shelter'
    if any(x in name for x in ('airport','convention','weather')):return 'public'
    if any(x in name for x in ('arena','park_v','art')):return 'recreation'
    if any(x in name for x in ('diner','cafe','bakery')):return 'dining'
    if 'laundry' in name:return 'laundry'
    if any(x in name for x in ('garage','bike','repair','workshop','outpost','atlas','nomad')):return 'workshop'
    if any(x in name for x in ('archive','books')):return 'archive'
    return 'retail'
def seed(s):return int.from_bytes(hashlib.sha256(str(s).encode()).digest()[:8],'big')
def transition(t):return any(s in t for s in ('stairs','elevator','ladder','ramp','slope','manhole'))
def partition(t):return t in {'t_wall','t_concrete_wall','t_wall_metal','t_imm_reinforced_glass_lab'} or 'door' in t
def rect(x0,y0,x1,y1):return {(x,y) for y in range(y0,y1+1) for x in range(x0,x1+1)}
def floor_groups(mod, entries):
    lookup=collections.defaultdict(list)
    for e in entries:
        o=e.get('object',{}); k=e.get('om_terrain')
        if isinstance(k,str) and len(o.get('rows',[]))==24 and all(len(r)==24 for r in o['rows']):lookup[k].append(e)
    groups=[];seen=set()
    for filename in ['overmap_special.json','city_buildings.json']:
        p=ROOT/'data/mods'/mod/filename
        if not p.exists():continue
        for s in json.loads(p.read_text()):
            levels=collections.defaultdict(dict)
            for o in s.get('overmaps',[]):
                if 'overmap' not in o:continue
                k=re.sub(r'_(north|south|east|west)$','',o['overmap'])
                if k not in lookup or k in seen:continue
                x,y,z=o['point'];levels[z][x,y]=(k,lookup[k]);seen.add(k)
            for z,level in sorted(levels.items()):groups.append((s['id'],z,level))
    for k,es in lookup.items():
        if k not in seen and k.startswith('ec_'):groups.append((k,0,{(0,0):(k,es)}))
    return groups
def local_records(o):
    for k,l in o.items():
        if k.startswith('place_') and isinstance(l,list):
            for a in l:
                if isinstance(a,dict) and isinstance(a.get('x'),int) and isinstance(a.get('y'),int):yield k,a
def build_grid(level,variant):
    T={};F={};fixed=set(); vehicle=set()
    for (cx,cy),(k,es) in level.items():
        ox,oy=cx*24,cy*24
        e=es[variant%len(es)];o=e['object'];t,f=decode(o)
        T.update({(x+ox,y+oy):v for (x,y),v in t.items()})
        F.update({(x+ox,y+oy):v for (x,y),v in f.items()})
        if o.get('place_vehicles'):vehicle.update(rect(ox,oy,ox+23,oy+23))
        for p,v in t.items():
            if transition(v):fixed.add((p[0]+ox,p[1]+oy))
        for p,v in f.items():
            if v.startswith('f_ec_'):fixed.add((p[0]+ox,p[1]+oy))
        for typ,a in local_records(o):
            if typ in {'place_npcs','place_toilets','place_nested','place_furniture','place_vehicles'}:fixed.add((a['x']+ox,a['y']+oy))
    return T,F,fixed,vehicle

def envelope(T):
    # Interior walls are reclaimed only when surrounded by building fabric.
    # The original exterior sill, façade, water, roof and void are preserved.
    floor={p for p,t in T.items() if indoor(t) or transition(t)}
    inside=floor.copy()
    for p,t in T.items():
        if not partition(t):continue
        x,y=p
        if ((x-1,y) in floor and (x+1,y) in floor) or ((x,y-1) in floor and (x,y+1) in floor):inside.add(p)
    # Merge junction cells between eligible partitions.
    for _ in range(2):
        inside.update(p for p,t in T.items() if partition(t) and all(n in inside for n in neighbors(p)))
    return inside

class Planner:
    def __init__(self,T,F,area,fixed,style,variant,rng):
        self.T=T;self.F=F;self.area=area;self.fixed=fixed;self.style=style;self.variant=variant;self.rng=rng
        self.rooms=[];self.corridors=set();self.stock=collections.Counter(); self.doors=set()
        self.wall='t_concrete_wall' if style in {'lab','security','industrial','factory'} else 't_wall'
        self.floor='t_thconc_floor' if style in {'lab','industrial','factory','harbor','parking'} else 't_floor'
    def paint(self,p,t):
        if p in self.area and p not in self.fixed:self.T[p]=t;self.F.pop(p,None)
    def line(self,c,axis,k):
        return {p for p in c if p[axis]==k}
    def cut(self,c,axis,k,door_targets):
        line=self.line(c,axis,k)
        if not line or line&self.fixed:return None
        # Walls span each continuous run, with a door at a valid crossing.
        doors=[]
        for run in comps(line):
            candidates=[p for p in run if all(n in c for n in ((p[0]-1,p[1]),(p[0]+1,p[1])) if axis==0)] if axis==0 else [p for p in run if (p[0],p[1]-1) in c and (p[0],p[1]+1) in c]
            if not candidates:return None
            doors.append(min(candidates,key=lambda p: min((abs(p[0]-q[0])+abs(p[1]-q[1]) for q in door_targets),default=0)+self.rng.random()))
        for p in line:self.paint(p,self.wall)
        for p in doors:
            self.paint(p,'t_door_metal_c' if self.style=='lab' else 't_door_c');self.doors.add(p)
        return c-line,doors
    def room(self,c,role):
        if len(c)<8:return
        self.rooms.append((c,role))
    def zones(self,c,roles,depth=0):
        # Corridor-first partition of complete floor. A room's entry is on the
        # corridor or on an explicitly connected supporting room, not a seam.
        x0,y0,x1,y1=bounds(c);w=x1-x0+1;h=y1-y0+1
        if len(c)<65 or min(w,h)<5 or depth>=5:
            self.room(c,roles[len(self.rooms)%len(roles)]);return
        axis=0 if w>h else 1
        if depth==0 and self.variant%3==1 and min(w,h)>=14:axis=1-axis
        lo,hi=(x0,x1) if axis==0 else (y0,y1)
        if hi-lo<9:self.room(c,roles[len(self.rooms)%len(roles)]);return
        mid=lo+int((hi-lo)*([.40,.52,.61][self.variant%3] if depth==0 else .5))
        # The principal corridor is three tiles wide with unequal room wings.
        if depth==0 and hi-lo>=16:
            for k in sorted(range(mid-3,mid+4),key=lambda k:abs(k-mid)):
                strip={p for p in c if k-1<=p[axis]<=k+1}
                walls={p for p in c if p[axis] in {k-2,k+2}}
                if not strip or walls&self.fixed:continue
                left={p for p in c if p[axis]<k-2};right={p for p in c if p[axis]>k+2}
                if min(len(left),len(right))<30:continue
                snapshot={p:(self.T[p],self.F.get(p)) for p in walls};before=self.doors.copy()
                l=self.cut(c,axis,k-2,strip);r=self.cut(c,axis,k+2,strip)
                if not l or not r:
                    self.doors=before
                    for p,(t,f) in snapshot.items():
                        self.T[p]=t
                        if f:self.F[p]=f
                        else:self.F.pop(p,None)
                    continue
                self.corridors.update(strip)
                for p in strip:self.paint(p,self.floor)
                for wing,rr in [(left,roles),(right,roles[max(1,len(roles)//2):]+roles[:max(1,len(roles)//2)])]:
                    for a in comps(wing):self.zones(a,rr,depth+1)
                return
        # Large manufacturing and retail halls maintain an open primary space.
        if (roles[0] in {'automobile_assembly','machine_shop','department_store','marine_engine_bay','restaurant_dining','public_waiting_hall'} and len(c)<1000):
            self.room(c,roles[len(self.rooms)%len(roles)]);return
        for k in sorted(range(lo+4,hi-3),key=lambda k:abs(k-mid)):
            result=self.cut(c,axis,k,self.doors|self.corridors)
            if not result:continue
            remaining,_=result
            for part in comps(remaining):
                r=roles if min(p[axis] for p in part)<k else roles[1:]+roles[:1]
                self.zones(part,r,depth+1)
            return
        self.room(c,roles[0])
    def residential_ring(self,c):
        x0,y0,x1,y1=bounds(c);w=x1-x0+1;h=y1-y0+1
        if min(w,h)<28 or len(c)<w*h*.82:return False
        # Central service core: ring passage encircles the stairs, with four
        # perimeter suites. Each suite enters a lounge rather than a bedroom.
        xmid=(x0+x1)//2 + [-2,1,3][self.variant%3]
        ymid=(y0+y1)//2 + [1,-2,2][self.variant%3]
        a,b=xmid-5,xmid+5;d,e=ymid-5,ymid+5
        core=rect(a,d,b,e);outer=rect(a-4,d-4,b+4,e+4)
        ring=(outer-core)&c
        corewall={p for p in core if p[0] in {a,b} or p[1] in {d,e}}&c
        wall={p for p in outer if p[0] in {a-4,b+4} or p[1] in {d-4,e+4}}&c
        if (wall|corewall)&self.fixed:return False
        for p in corewall|wall:self.paint(p,self.wall)
        for p in [(xmid,d),(xmid,e),(a,ymid),(b,ymid),(xmid,d-4),(xmid,e+4),(a-4,ymid),(b+4,ymid)]:
            if p in c:self.paint(p,'t_door_c');self.doors.add(p)
        self.corridors.update(ring-wall)
        # Keep the core interior a service lobby; don't furnish stair approaches.
        inside=core-corewall
        self.room(inside&c,'building_vestibule')
        # Four outer sectors, staggered transverse walls, lounge against ring.
        wings=[(rect(x0,y0,x1,d-5),1),(rect(x0,e+5,x1,y1),1),(rect(x0,d-4,a-5,e+4),0),(rect(b+5,d-4,x1,e+4),0)]
        for n,(box,axis) in enumerate(wings):
            wing=box&c
            if len(wing)<24:continue
            # Separate corner suites with doors toward ring-side lounge.
            wx0,wy0,wx1,wy1=bounds(wing)
            div=(wx0+wx1)//2 if axis==1 else (wy0+wy1)//2
            cut=self.cut(wing,1-axis,div,self.doors|self.corridors)
            parts=comps(cut[0]) if cut else [wing]
            for j,part in enumerate(parts):
                self.zones(part,(['penthouse_lounge','luxury_bedroom','ensuite','luxury_island_kitchen','family_dining_room','home_office'] if n%2==0 else ['compact_apartment_lounge','guest_bedroom','compact_washroom','family_kitchen','family_dining_room','laundry_room']),2)
        return True
    def furnish(self,c,role,choice):
        r=ROOM[role]; layout=r['layouts'][choice%4]
        surface={'bath':'t_linoleum_gray','bed':'t_carpet_wood_green','lounge':'t_carpet_wood_green','dining':'t_floor','island':'t_linoleum_gray','lab':'t_thconc_floor'}.get(r['shape'])
        if surface in DEFS:
            for p in c:
                if p not in self.fixed and p not in self.doors and p not in self.corridors:self.T[p]=surface
        x0,y0,x1,y1=bounds(c);w=x1-x0+1;h=y1-y0+1
        accessible={p for p in c if p not in self.fixed and all(n not in self.doors for n in neighbors(p))}
        if not accessible:return
        # Keep intact coordinated clusters; scale by translating, never scaling
        # individual furniture coordinates into scattered arbitrary positions.
        entries=layout['furniture']; fw=max(a[0] for a in entries)-min(a[0] for a in entries)+1;fh=max(a[1] for a in entries)-min(a[1] for a in entries)+1
        mx=min(a[0] for a in entries);my=min(a[1] for a in entries)
        if role in {'automobile_assembly','conveyor_transfer'} and len(c)>120:
            for yy in range(y0+2,y1-1,5):
                for xx in range(x0+2,x1-1):
                    p=(xx,yy)
                    if p in accessible and 'f_imm_roller_conveyor_segment' in DEFS:self.F[p]='f_imm_roller_conveyor_segment'
                    q=(xx,yy-1)
                    if xx%7==0 and q in accessible and 'f_imm_automated_assembly_arm' in DEFS:self.F[q]='f_imm_automated_assembly_arm'
        else:
            candidates=[]
            for by in range(y0,y1-fh+2):
                for bx in range(x0,x1-fw+2):
                    tiles=[((bx+x-mx,by+y-my),f) for x,y,f in entries]
                    if all(p in accessible for p,f in tiles):
                        candidates.append((min(bx-x0,x1-(bx+fw-1))+min(by-y0,y1-(by+fh-1)),self.rng.random(),tiles))
            if candidates:
                _,_,tiles=min(candidates)
                for p,f in tiles:self.F[p]=f;self.stock[f]+=1
                # Additional matching seating/workstations in truly large rooms.
                if len(c)>110 and role in {'patient_ward','open_plan_office','communal_sleeping_quarters','restaurant_dining','cafe_seating','wet_chemistry_lab','machine_shop','department_store'}:
                    for _,_,more in sorted(candidates)[:]:
                        if all(p not in self.F and all(n not in self.F for n in neighbors(p)) for p,f in more):
                            for p,f in more:self.F[p]=f;self.stock[f]+=1
                        if sum(p in self.F for p in c)>len(c)*.27:break
            else:
                # Small support rooms use a compact wall-side subset.
                for x,y,f in entries[:3]:
                    opts=[p for p in accessible if p not in self.F and any(n not in c for n in neighbors(p))]
                    if opts:self.F[min(opts,key=lambda p:(p[1],p[0]))]=f;self.stock[f]+=1
        # Extend wall runs using the exact furniture model already present.
        # This gives counters/conveyors a continuous front instead of islands
        # of single appliances.
        if r['shape'] in {'island','lab','workshop','production','storage','office'}:
            for p,f in list(self.F.items()):
                if p not in c or not any(k in f for k in ('counter','workbench','lab_bench','conveyor')):continue
                for q in [(p[0]+1,p[1]),(p[0]-1,p[1])]:
                    if q in accessible and q not in self.F and any(n not in c for n in neighbors(q)):self.F[q]=f
        if r['shape'] in {'lounge','bed'} and len(c)>=45:
            for f in ('f_imm_low_bookcase','f_imm_side_table','f_imm_ceramic_interior_planter'):
                opts=[p for p in accessible if p not in self.F and any(n not in c for n in neighbors(p)) and all(n not in self.F for n in neighbors(p))]
                if opts:self.F[min(opts,key=lambda p:(p[1],p[0]))]=f
        center=min(accessible,key=lambda p:abs(p[0]-(x0+x1)/2)+abs(p[1]-(y0+y1)/2)+(8 if p in self.F else 0))
        if center not in self.F and r['light']:self.T[center]=r['light']
    def run(self):
        groups=comps(self.area)
        roles=PROGRAMS[self.style].split()
        for c in groups:
            if len(c)<12:continue
            for p in c:self.paint(p,self.floor)
            if self.style!='residential' or not self.residential_ring(c):self.zones(c,roles)
        for n,(c,r) in enumerate(self.rooms):self.furnish(c,r,n+self.variant)
        # Doors, fixed fixtures and transition approaches cannot be blocked.
        for p in self.doors|self.fixed:
            for n in neighbors(p):
                if n not in self.fixed and n in self.area:self.F.pop(n,None)
        # Remove only new obstructions until each architectural floor component
        # is navigable; keep existing authored unique fixtures.
        open_t={p for p in self.T if pass_t(self.T[p])}
        for c in comps(open_t):
            if len(c)<4:continue
            parts=comps({p for p in c if pass_f(self.F.get(p))})
            if len(parts)>1:
                for p in c:
                    if p not in self.fixed and p in self.F and not pass_f(self.F[p]):
                        ns=[n for n in neighbors(p) if n in c and pass_f(self.F.get(n))]
                        if len(ns)>=2:self.F.pop(p,None)
                # A remaining isolated walkable pocket is a genuine obstruction.
                if len(comps({p for p in c if pass_f(self.F.get(p))}))>1:
                    for p in c:
                        if p not in self.fixed and p in self.area and not pass_f(self.F.get(p)):self.F.pop(p,None)

def compile_floor(mod,name,z,level,stats):
    count=max(len(es) for k,es in level.values())
    multi=len(level)>1
    # Fixed shell for independently weighted multi-chunk options; alternative
    # structural programs use existing deterministic _v1/_v2/_v3 specials.
    vmatch=re.search(r'_v([1234])$',name)
    structural=(int(vmatch[1])-1 if vmatch else seed(name)%3)
    source=[build_grid(level,i) for i in range(count)]
    T0,F0,_,_=source[0]
    if all(not indoor(t) for t in T0.values()):return
    shared=set.intersection(*(envelope(t) for t,f,p,v in source)) if multi else None
    fixed=set.union(*(p|v for t,f,p,v in source))
    for i,(T,F,p,v) in enumerate(source):
        oldT=T.copy();oldF=F.copy()
        area=(shared if multi else envelope(T))-fixed
        # Keep access tiles around stairs, toilets, NPCs and vehicle footprints.
        area-=set(n for p in fixed for n in neighbors(p))
        style=program(mod,name,z)
        planner=Planner(T,F,area,fixed,style,structural if multi else (structural+i)%3,random.Random(seed((name,z,structural if multi else i))))
        planner.run()
        # Finish changes on a chunk-local basis; retain original placement
        # payloads, relocate only entities/loot now on blocking walls.
        for (cx,cy),(k,es) in level.items():
            if i>=len(es):continue
            o=es[i]['object'];ox,oy=cx*24,cy*24
            coords=rect(ox,oy,ox+23,oy+23)
            choices=[q for q in coords if indoor(T[q]) and pass_t(T[q]) and pass_f(F.get(q)) and q not in fixed]
            occupied=set()
            for typ,a in local_records(o):
                pos=(ox+a['x'],oy+a['y'])
                if typ not in {'place_monster','place_items','place_loot','place_fields'}:continue
                if 'water' in oldT[pos] or pos in fixed:continue
                if typ=='place_monster' and ('water' in str(a.get('group')) or 'aquatic' in str(a.get('monster'))):continue
                if choices and (not pass_t(T[pos]) or (typ=='place_monster' and not pass_f(F.get(pos)))):
                    q=min(choices,key=lambda q:abs(q[0]-pos[0])+abs(q[1]-pos[1])+100*(q in occupied))
                    a['x'],a['y']=q[0]-ox,q[1]-oy;occupied.add(q)
            if any(T[q]!=oldT[q] or F.get(q)!=oldF.get(q) for q in coords):
                encode({(x-ox,y-oy):T[x,y] for x,y in coords},{(x-ox,y-oy):F[x,y] for x,y in coords if (x,y) in F},24,24,o)
                stats['chunks']+=1
        stats['rooms']+=len(planner.rooms);stats['floor_options']+=1

def main():
    a=argparse.ArgumentParser();a.add_argument('--phase',choices=['major','other'],required=True);args=a.parse_args()
    for mod in MODS:
        if (mod in MAJOR)!=(args.phase=='major'):continue
        path=ROOT/'data/mods'/mod/'mapgen.json';entries=json.loads(path.read_text());stats=collections.Counter()
        for name,z,level in floor_groups(mod,entries):compile_floor(mod,name,z,level,stats)
        save(path,entries);print(mod,dict(stats),flush=True)
if __name__=='__main__':main()
