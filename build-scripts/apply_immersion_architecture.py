#!/usr/bin/env python3
"""Offline room-aware location compiler. Retains existing instance IDs and seams."""
import collections
import copy
import hashlib
import json
import pathlib
import random
import re
import string
import subprocess

ROOT=pathlib.Path(__file__).resolve().parents[1]
MODS='aquatic_expansion better_interiors forgotten_places last_evacuation lost_prototypes megastructures modern_homes renewable_industry specialist_survivors survivor_camp_plus underground_expansion urban_diversity vehicle_engineering_expanded vertical_cataclysm'.split()
BASE='4a8940495d5ea8096fc7596cd247bc3a44bea4f4'
MANIFEST=json.loads(pathlib.Path(__file__).with_name('immersion_room_manifest.json').read_text())
ROOMS=MANIFEST['rooms']
ROOM_BY_ID={r['id']:r for r in ROOMS}
PROFILE={
 'aquatic_expansion':['maritime','precision_industry','production_and_utilities','corporate'],
 'better_interiors':['everyday_residential','luxury_residential','kitchens_and_food','sanitation_and_service'],
 'forgotten_places':['retail_and_hospitality','everyday_residential','clinical','corporate','kitchens_and_food'],
 'last_evacuation':['security_and_response','clinical','retail_and_hospitality','survivor_and_rural','sanitation_and_service'],
 'lost_prototypes':['research','clinical','security_and_response','corporate','production_and_utilities'],
 'megastructures':['production_and_utilities','precision_industry','corporate','recreation_and_public','retail_and_hospitality'],
 'modern_homes':['everyday_residential','luxury_residential','kitchens_and_food','sanitation_and_service'],
 'renewable_industry':['production_and_utilities','precision_industry','corporate'],
 'specialist_survivors':['survivor_and_rural','clinical','everyday_residential','precision_industry'],
 'survivor_camp_plus':['survivor_and_rural','everyday_residential','sanitation_and_service'],
 'underground_expansion':['production_and_utilities','precision_industry','security_and_response','survivor_and_rural'],
 'urban_diversity':['retail_and_hospitality','corporate','kitchens_and_food','everyday_residential','sanitation_and_service','recreation_and_public'],
 'vehicle_engineering_expanded':['precision_industry','outdoor_and_transitional'],
 'vertical_cataclysm':['luxury_residential','everyday_residential','corporate','sanitation_and_service','kitchens_and_food'],
}
DEFS={}
for p in list((ROOT/'data/json/furniture_and_terrain').rglob('*.json'))+[p for m in MODS+['immersion_furniture_core'] for p in (ROOT/'data/mods'/m).glob('*.json')]:
    try: data=json.loads(p.read_text())
    except ValueError:continue
    if not isinstance(data,list):continue
    for o in data:
        if isinstance(o,dict) and o.get('type') in {'terrain','furniture'}:
            i=o.get('id',o.get('abstract'))
            for j in i if isinstance(i,list) else [i]:
                if isinstance(j,str):DEFS[j]=o

def prop(i,k,default=None):
    seen=set()
    while isinstance(i,str) and i in DEFS and i not in seen:
        seen.add(i); o=DEFS[i]
        if k in o:return o[k]
        i=o.get('copy-from')
    return default

def indoor(t):
    return isinstance(t,str) and any(x in t for x in ('floor','carpet','linoleum','t_imm_light','rubber_wood')) and not any(x in t for x in ('roof','open_air','pavement','water','stairs','floor_glass','floor_grate'))
def pass_t(t):
    return isinstance(t,str) and ('door' in t or 'curtain_c' in t or 'glass_c' in t or prop(t,'move_cost',0)>0) and not any(x in t for x in ('open_air','water_dp','swater_dp','lava'))
def pass_f(f): return not f or f=='f_null' or prop(f,'move_cost_mod',-1)>=0
def neighbors(p):
    x,y=p;return ((x+1,y),(x-1,y),(x,y+1),(x,y-1))
def comps(points):
    remaining=set(points);result=[]
    while remaining:
        p=min(remaining);remaining.remove(p);q=[p]
        for v in q:
            for n in neighbors(v):
                if n in remaining:remaining.remove(n);q.append(n)
        result.append(set(q))
    return result
def walk(T,F):return {p for p,t in T.items() if pass_t(t) and pass_f(F.get(p))}
def connectivity(old,T,F):
    labels={p:i for i,c in enumerate(comps(walk(T,F))) for p in c}
    return all(len({labels[p] for p in c if p in labels})<=1 for c in old)
def bounds(c):
    return min(x for x,y in c),min(y for x,y in c),max(x for x,y in c),max(y for x,y in c)
def protected_points(o,W,H):
    p=set()
    for key,entries in o.items():
        if not key.startswith('place_') or not isinstance(entries,list):continue
        for item in entries:
            if not isinstance(item,dict) or 'x' not in item or 'y' not in item:continue
            x,y=item['x'],item['y']
            # Area loot is retained as an area, not a hard reservation of every tile.
            if isinstance(x,int) and isinstance(y,int):p.add((x,y))
            elif key in {'place_npcs','place_vehicles','place_toilets','place_furniture','place_nested','place_monster','place_monsters'}:
                xx=range(x[0],x[1]+1) if isinstance(x,list) else [x]
                yy=range(y[0],y[1]+1) if isinstance(y,list) else [y]
                p.update((a,b) for a in xx for b in yy)
    p.update((x,y) for x in range(W) for y in range(H) if x in {0,W-1} or y in {0,H-1})
    return p

def collections_for(mod,label):
    profile=PROFILE[mod][:]
    if mod=='vertical_cataclysm':
        if 'medical' in label:profile=['clinical','sanitation_and_service','corporate']
        elif any(k in label for k in ['corporate','skyscraper']):profile=['corporate','recreation_and_public','sanitation_and_service','kitchens_and_food']
        elif 'parking' in label:profile=['production_and_utilities','security_and_response','corporate']
        elif 'garden' in label:profile=['luxury_residential','outdoor_and_transitional','everyday_residential','kitchens_and_food']
        elif 'hotel' in label:profile=['luxury_residential','retail_and_hospitality','sanitation_and_service','kitchens_and_food']
    if mod=='megastructures':
        if 'auto' in label:profile=['production_and_utilities','precision_industry','corporate','security_and_response']
        elif any(k in label for k in ['shopping','park','convention','arena']):profile=['retail_and_hospitality','recreation_and_public','kitchens_and_food','corporate','sanitation_and_service']
        elif 'airport' in label:profile=['retail_and_hospitality','security_and_response','production_and_utilities','corporate']
        elif 'hydro' in label:profile=['production_and_utilities','precision_industry','corporate']
        elif 'satellite' in label:profile=['research','corporate','production_and_utilities','security_and_response']
    if mod=='lost_prototypes':
        if 'shelter' in label:profile=['security_and_response','luxury_residential','clinical','production_and_utilities']
        elif 'engineering' in label:profile=['precision_industry','research','production_and_utilities','security_and_response']
    if mod=='urban_diversity':
        if 'apartments' in label:profile=['everyday_residential','sanitation_and_service','kitchens_and_food']
        elif any(k in label for k in ['cafe','diner','bakery']):profile=['kitchens_and_food','retail_and_hospitality','sanitation_and_service']
        elif 'office' in label:profile=['corporate','sanitation_and_service']
        elif 'bike' in label:profile=['precision_industry','retail_and_hospitality']
    if mod=='forgotten_places':
        if 'clinic' in label:profile=['clinical','sanitation_and_service']
        elif 'diner' in label:profile=['kitchens_and_food','retail_and_hospitality']
        elif 'motel' in label:profile=['everyday_residential','sanitation_and_service','retail_and_hospitality']
        elif 'depot' in label or 'storage' in label:profile=['precision_industry','production_and_utilities','corporate']
    return profile

def shape_hint(oldf,area):
    s=' '.join(oldf)
    if any(k in s for k in ['toilet','bathtub','shower','washbasin']) and area<70:return 'bath'
    if any(k in s for k in ['range','kitchen_sink','oven','fridge','refrigerator']) and area<110:return 'kitchen'
    if any(k in s for k in ['hospital_bed','exam','dialysis','operating']):return 'clinical'
    if any(k in s for k in ['containment','specimen','fume_hood','centrifuge','spectrometer','lab_bench']):return 'lab'
    if any(k in s for k in ['lathe','robotic_arm','assembly_arm','conveyor','hydraulic_press','workbench']):return 'workshop'
    if any(k in s for k in ['bed','wardrobe','dresser']) and area<85:return 'bed'
    if any(k in s for k in ['sofa','armchair','loveseat','sectional']):return 'lounge'
    if any(k in s for k in ['reception','checkout']):return 'reception'
    if any(k in s for k in ['desk','office_chair','filing']):return 'office'
    return None

def candidate_room(profile,shape,area,rng,used,previous,oldf):
    options=[r for r in ROOMS if r['collection'] in profile]
    if not options:options=ROOMS
    if area<23:
        small=[r for r in options if r['shape'] in {'bath','utility','bed','entry','study','storage','office'}]
        if small:options=small
    if shape:
        matching=[r for r in options if r['shape']==shape or (shape=='clinical' and r['shape']=='ward') or (shape=='workshop' and r['shape'] in {'machine','assembly'})]
        if matching:options=matching
    # Preserve semantic adjacency preference but choose varied roles.
    def score(r):
        f={v for l in r['layouts'][:1] for x,y,v in l['furniture']}
        return (5 if r['id'] not in used else -10) + (3 if previous and r['shape'] in previous['adjacent'] else 0) + (len(profile)-profile.index(r['collection']))*.6 + len(f&set(oldf))*.7 + rng.random()*4
    return max(options,key=score)

def partition(room,T,F,protected,rng,mod,label,oldwalk,stats):
    # Preserve large open industrial/assembly rooms. Residential and research benefit from subdivision.
    if len(room)<(58 if mod in {'vertical_cataclysm','lost_prototypes','modern_homes','better_interiors'} else 82) or mod in {'aquatic_expansion','renewable_industry','vehicle_engineering_expanded'} or (mod=='megastructures' and any(k in label for k in ['auto','hydro','arena'])):return
    x0,y0,x1,y1=bounds(room);w=x1-x0+1;h=y1-y0+1
    if min(w,h)<6:return
    if len(room)<w*h*.65:return
    axis=0 if w>=h else 1
    choices=[]
    for a in (axis,1-axis):
        lo,hi=(x0,x1) if a==0 else (y0,y1)
        if hi-lo<8:continue
        for k in range(lo+3,hi-2):
            line={(x,y) for x,y in room if (x if a==0 else y)==k}
            if len(line)<5 or line&protected:continue
            # Avoid ending a new wall in the middle of an opening or at a tile seam.
            left=min(line);right=max(line)
            if a==0:
                ends=[(left[0],left[1]-1),(right[0],right[1]+1)]
            else:ends=[(left[0]-1,left[1]),(right[0]+1,right[1])]
            if any(p not in T or (pass_t(T[p]) and p[0] not in {0,23} and p[1] not in {0,23}) for p in ends):continue
            if any(F.get(p,'').startswith('f_ec_') for p in line):continue
            choices.append((line,a,k,abs(k-(lo+hi)/2)+rng.random()*3))
    if not choices:return
    line,a,k,_=min(choices,key=lambda v:v[3])
    d=next(iter(line&protected),None)
    if d is None:
        d=sorted(line)[rng.randrange(1,len(line)-1)]
    backup={p:(T[p],F.get(p)) for p in line}
    wall='t_concrete_wall' if mod=='lost_prototypes' else 't_wall'
    door='t_door_metal_c' if mod=='lost_prototypes' else 't_door_c'
    for p in line:
        T[p]=door if p==d else wall;F.pop(p,None)
    if not connectivity(oldwalk,T,F):
        for p,(t,f) in backup.items():
            T[p]=t
            if f:F[p]=f
        return
    stats['partitions']+=1

def fit(room,T,F,profile,rng,protected,mod,label,used,previous,oldwalk,stats,o):
    x0,y0,x1,y1=bounds(room);w=x1-x0+1;h=y1-y0+1
    if len(room)<10 or min(w,h)<2:return previous
    # Never decorate narrow corridors as a room. Service and circulation get occasional benches elsewhere.
    if min(w,h)<=2 and len(room)>12:return previous
    oldf=[F[p] for p in sorted(room) if p in F]
    hint=shape_hint(oldf,len(room))
    if mod in {'vertical_cataclysm','better_interiors','modern_homes'} and hint in {'kitchen','bed','lounge'}:
        if previous and previous['shape']==hint:hint=None
        if hint=='kitchen' and len(room)>45 and not any('linoleum' in T[p] for p in room):hint=None
    if mod=='megastructures' and 'auto' in label and len(room)>50:
        hint='workshop'
    if mod=='lost_prototypes' and any('containment' in f or 'sample_chamber' in f for f in oldf):
        hint='containment'
    r=candidate_room(profile,hint,len(room),rng,used,previous,oldf)
    # Keep stair/door approaches, special props and existing named placements.
    threshold={p for p in room if any('door' in str(T.get(n,'')) or 'stairs' in str(T.get(n,'')) or 'elevator' in str(T.get(n,'')) for n in neighbors(p))}
    avail={p for p in room if p not in protected and p not in threshold and not str(F.get(p,'')).startswith('f_ec_')}
    if len(avail)<5:return previous
    old={p:F[p] for p in avail if p in F}
    for p in avail:F.pop(p,None)
    # Large spaces receive multiple coordinated stations; small rooms use fewer anchors.
    zones=[room]
    if len(room)>76 and min(w,h)>=5:
        axis=0 if w>=h else 1;mid=(x0+x1)//2 if axis==0 else (y0+y1)//2
        zones=[{p for p in room if p[axis]<mid},{p for p in room if p[axis]>mid}]
        zones=[z for z in zones if len(z)>=20] or [room]
    occupied=[];success=0
    for zi,z in enumerate(zones):
        rr=r if zi==0 else candidate_room(profile,None,len(z),rng,used,r,oldf)
        layout=rr['layouts'][rng.randrange(4)]
        zx,zy,zxx,zyy=bounds(z);zw=zxx-zx+1;zh=zyy-zy+1
        remaining=avail&z
        maxcount=max(3,min(len(layout['furniture']),len(z)//3,len(remaining)))
        # Clip anchors to room geometry with nearest feasible position.
        for x,y,f in layout['furniture'][:maxcount]:
            if not remaining:break
            # Never stretch a five-tile furniture cluster across a giant room.
            sw=min(zw-1,4);sh=min(zh-1,4)
            # Kitchens and wall workstations align on an edge; lounge and machinery islands sit inward.
            left=zx+(zw-1-sw)//2
            top=zy if rr['shape'] in {'kitchen','bath','office','control','storage','utility'} else zy+(zh-1-sh)//2
            tx=left+round((x-1)*sw/4);ty=top+round((y-1)*sh/4)
            candidates=sorted(remaining,key=lambda p:(abs(p[0]-tx)+abs(p[1]-ty),p))[:8]
            for p in candidates:
                F[p]=f
                if connectivity(oldwalk,T,F):
                    remaining.remove(p);avail.remove(p);occupied.append(p);success+=1
                    break
                F.pop(p,None)
        if success:
            # Purpose-specific supporting pieces from vanilla, plus linked matching stations.
            # Fit adjacent to the main furniture, maintaining old circulation.
            support={
                'lounge':['f_armchair','f_floor_lamp','f_indoor_plant'],
                'bed':['f_dresser','f_indoor_plant','f_floor_lamp'],
                'bunks':['f_bed','f_dresser','f_chair'],
                'kitchen':['f_counter','f_counter','f_chair'],
                'island':['f_counter','f_chair','f_chair'],
                'dining':['f_chair','f_chair','f_chair','f_chair'],
                'bath':['f_trashcan','f_vanity'],
                'office':['f_chair','f_bookcase','f_indoor_plant'],
                'study':['f_bookcase','f_chair','f_floor_lamp'],
                'meeting':['f_chair','f_chair','f_chair','f_chair'],
                'assembly':['f_imm_roller_conveyor_segment','f_imm_roller_conveyor_segment','f_imm_automated_assembly_arm','f_workbench'],
                'machine':['f_imm_machinery_control_panel','f_workbench','f_imm_hose_reel_station'],
                'workshop':['f_workbench','f_imm_industrial_tool_board','f_chair'],
                'lab':['f_imm_stainless_lab_counter','f_imm_stainless_lab_counter','f_chair'],
                'containment':['f_imm_reinforced_sample_chamber','f_imm_research_monitoring_console','f_imm_chemical_emergency_eyewash'],
                'clinical':['f_chair','f_imm_iv_infusion_stand','f_imm_patient_monitoring_workstation'],
                'ward':['f_imm_adjustable_hospital_bed','f_imm_iv_infusion_stand','f_chair'],
                'control':['f_chair','f_chair','f_desk'],
                'reception':['f_chair','f_chair','f_indoor_plant'],
                'checkout':['f_displaycase','f_displaycase','f_chair'],
                'display':['f_displaycase','f_displaycase','f_indoor_plant'],
                'checkpoint':['f_chair','f_imm_guard_station_bench','f_imm_security_divider_barricade'],
                'fitness':['f_imm_fitness_treadmill','f_bench','f_bench'],
                'arcade':['f_imm_retro_arcade_cabinet','f_imm_modern_arcade_cabinet','f_chair'],
                'storage':['f_rack','f_rack'],
                'utility':['f_imm_electrical_control_cabinet','f_imm_industrial_tool_cabinet'],
            }.get(rr['shape'],['f_chair','f_indoor_plant'])
            anchors=[p for p in occupied if p in z]
            for ff in support[:max(0,min(len(support),len(z)//3-len(anchors)))]:
                if ff not in DEFS or not anchors:continue
                candidates=sorted(remaining,key=lambda p:(min(abs(p[0]-a[0])+abs(p[1]-a[1]) for a in anchors),p))
                for p in candidates[:6]:
                    F[p]=ff
                    if connectivity(oldwalk,T,F):
                        remaining.remove(p);avail.remove(p);occupied.append(p);stats['support fixtures']+=1;break
                    F.pop(p,None)
            used.add(rr['id']); stats['room fitouts']+=1;stats['role:'+rr['id']]+=1
            free=[p for p in z if p in avail and p not in F and p not in protected and p not in threshold]
            if free and rr['light'] and rng.random()<.70:
                # Terrain emitters use appropriate base floor; avoid changing special floor material.
                light=rr['light'];p=min(free,key=lambda p:(abs(p[0]-(zx+zxx)/2)+abs(p[1]-(zy+zyy)/2),p))
                if T[p] in {'t_floor','t_thconc_floor','t_strconc_floor','t_linoleum_gray','t_linoleum_white','t_metal_floor'}:
                    oldt=T[p];T[p]=light
                    if not connectivity(oldwalk,T,F):T[p]=oldt
                    else:stats['lights']+=1
            # Low-volume supplemental loot, attached to actual new furniture.
            if occupied and rng.random()<.18 and mod not in {'specialist_survivors','survivor_camp_plus'}:
                p=occupied[-1];o.setdefault('place_items',[]).append({'item':rr['loot'],'x':p[0],'y':p[1],'chance':15});stats['room loot']+=1
            # Additional role-specific encounters in large non-residential facilities only.
            if len(z)>35 and free and mod in {'lost_prototypes','megastructures','last_evacuation','aquatic_expansion'} and rng.random()<.23:
                p=rng.choice([p for p in free if p not in F]);mon=rr['monster']
                if mod=='aquatic_expansion' and mon=='mon_zombie_swimmer':mon='mon_zombie'
                o.setdefault('place_monster',[]).append({'monster':mon,'x':p[0],'y':p[1],'chance':65,'one_or_none':True});stats['room encounters']+=1
    if not success:
        F.update(old);return previous
    return r

# The original encoded rows already use UTF-8 map keys; use printable ASCII first
# and Latin-1 single codepoints when the pair set exceeds that alphabet.
CHARS=''.join(c for c in string.ascii_letters+string.digits+string.punctuation if c not in {'\\','"',' '})+''.join(chr(i) for i in range(0x00a1,0x017f) if i!=0xad)
def encode(T,F,W,H,o):
    pairs={};terr={};furn={};rows=[]
    for y in range(H):
        row=''
        for x in range(W):
            p=(x,y);pair=(T[p],F.get(p))
            if pair not in pairs:
                ch=CHARS[len(pairs)];pairs[pair]=ch;terr[ch]=pair[0]
                if pair[1]:furn[ch]=pair[1]
            row+=pairs[pair]
        rows.append(row)
    o['rows']=rows;o['terrain']=terr;o['furniture']=furn

def transform(entry,mod,variant,stats):
    o=entry.get('object',{});rows=o.get('rows',[])
    label=str(entry.get('om_terrain',entry.get('nested_mapgen_id','')))
    if not rows:
        if mod=='vehicle_engineering_expanded' and o.get('place_vehicles'):
            # The vehicle-only map has no rooms; preserve its footprint and add only a corner staging prop.
            o.setdefault('place_furniture',[]).append({'furn':'f_imm_hose_reel_station','x':2,'y':2});stats['vehicle staging']+=1
        return
    H=len(rows);W=len(rows[0])
    if H!=W or any(len(r)!=W for r in rows):return
    if not entry.get('om_terrain'):return  # camp construction/update maps retain exact recipe footprints
    t=o.get('terrain',{});f=o.get('furniture',{})
    T={(x,y):t.get(ch,o.get('fill_ter')) for y,row in enumerate(rows) for x,ch in enumerate(row)}
    F={(x,y):f[ch] for y,row in enumerate(rows) for x,ch in enumerate(row) if ch in f and f[ch]!='f_null'}
    if not all(isinstance(v,str) for v in list(T.values())+list(F.values())):return
    initial_t=T.copy();initial_f=F.copy(); protected=protected_points(o,W,H)
    oldwalk=comps(walk(T,F));seed=int.from_bytes(hashlib.sha256((mod+label+str(variant)).encode()).digest()[:8],'big');rng=random.Random(seed)
    if o.get('place_vehicles'):
        # Avoid vehicle swept footprint, including large boat hulls. For land prototypes use only corners.
        if mod=='vehicle_engineering_expanded':
            for p,ff in [((2,2),'f_imm_hose_reel_station'),((3,2),'f_imm_industrial_tool_cabinet')]:
                if p not in protected and p in T and pass_t(T[p]):F[p]=ff
            if F!=initial_f and connectivity(oldwalk,T,F):encode(T,F,W,H,o);stats['vehicle staging']+=1
        return
    profile=collections_for(mod,label)
    eligible={p for p,t in T.items() if indoor(t) and p[0] not in {0,W-1} and p[1] not in {0,H-1}}
    # Do not touch an exposed exterior or a roof simply to satisfy a numeric quota.
    if not eligible:
        if mod in {'aquatic_expansion','megastructures','last_evacuation'} and F:
            yard=[p for p in F if p not in protected and ('pavement' in T[p] or 'dock' in T[p]) and F[p].startswith('f_imm_')]
            if len(yard)>=4:
                # Relocate existing yard furniture into small coherent stations; preserve specialty IDs.
                anchor=min(yard,key=lambda p:(p[1],p[0]))
                group=['f_imm_deck_winch_housing','f_imm_deck_mooring_bitts','f_imm_mooring_cleat'] if 'dock' in T[anchor] else ['f_imm_assembly_workbench','f_imm_industrial_tool_cabinet','f_imm_hose_reel_station']
                for p in yard:F.pop(p,None)
                free=sorted([p for p,t in T.items() if p not in protected and p not in F and t==T[anchor]],key=lambda p:(abs(p[0]-anchor[0])+abs(p[1]-anchor[1]),p))
                for p,f in zip(free,group):F[p]=f
                if connectivity(oldwalk,T,F):encode(T,F,W,H,o);stats['yard stations']+=1
        return
    for _ in range(3 if mod in {'vertical_cataclysm','lost_prototypes','modern_homes','better_interiors'} else 1):
        prior=stats['partitions']
        for room in comps({p for p in eligible if indoor(T[p])}):
            partition(room,T,F,protected,rng,mod,label,oldwalk,stats)
        if stats['partitions']==prior:break
    eligible={p for p in eligible if indoor(T[p])}
    rooms=sorted(comps(eligible),key=lambda c:(bounds(c)[1],bounds(c)[0]))
    used=set();prev=None
    for room in rooms:
        prev=fit(room,T,F,profile,rng,protected,mod,label,used,prev,oldwalk,stats,o)
    if not connectivity(oldwalk,T,F):
        raise RuntimeError(('disconnected',mod,label,variant))
    # Small scene additions are sparse and use the correct collection narrative, not arbitrary graffiti.
    if used and rng.random()<.12 and not o.get('place_graffiti') and mod not in {'specialist_survivors','survivor_camp_plus'}:
        p=next((p for p in sorted(eligible) if p not in protected and p not in F),None)
        if p:
            scenes=[s for s in MANIFEST['scenes'] if s['nested_mapgen_id'].startswith('imm_scene_'+profile[0]+'_')]
            s=rng.choice(scenes)['object']['place_graffiti'][0] if scenes else None
            if s:o.setdefault('place_graffiti',[]).append({'x':p[0],'y':p[1],'text':s['text']});stats['scenes']+=1
    if T!=initial_t or F!=initial_f:
        assert all(T[p]==initial_t[p] for p in protected if p in T)
        encode(T,F,W,H,o);stats['changed layouts']+=1

def main():
    totals=collections.Counter();report={}
    for mod in MODS:
        p=ROOT/'data/mods'/mod/'mapgen.json'
        source=json.loads(subprocess.check_output(['git','show',BASE+':'+str(p.relative_to(ROOT))],cwd=ROOT))
        stats=collections.Counter();out=[];seen=collections.Counter();freq=collections.Counter(str(e.get('om_terrain')) for e in source)
        for e in source:
            key=str(e.get('om_terrain'));i=seen[key];seen[key]+=1
            new=copy.deepcopy(e);transform(new,mod,i,stats);out.append(new)
            # Existing special-level variants and chunk weights retain their structure.
            # Small standalone buildings get three equally weighted, independent interior variants.
            if mod in {'better_interiors','forgotten_places','modern_homes','renewable_industry','specialist_survivors','survivor_camp_plus','underground_expansion','urban_diversity'} and key!='None' and i==0 and freq[key]<3 and new!=e and not e.get('object',{}).get('place_vehicles'):
                for v in range(freq[key],3):
                    clone=copy.deepcopy(e);transform(clone,mod,v,stats);out.append(clone)
                stats['additional variants']+=3-freq[key]
        # Compact each entry into one line; preserves readable diffs at definition granularity.
        p.write_text('[\n'+',\n'.join('  '+json.dumps(e,ensure_ascii=False,separators=(',',':')) for e in out)+'\n]\n')
        totals.update(stats);report[mod]={k:v for k,v in stats.items() if not k.startswith('role:')}
        print(mod,len(source),'->',len(out),report[mod],flush=True)
    report['total']={k:v for k,v in totals.items() if not k.startswith('role:')}
    report['used_roles']=sorted(k[5:] for k in totals if k.startswith('role:'))
    pathlib.Path(__file__).with_name('immersion_architecture_report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report['total'],'distinct room roles',len(report['used_roles']),flush=True)

if __name__=='__main__': main()
