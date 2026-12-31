"""Preserve encounter payloads, repair blocked positions and add themed encounters
only to occupied rooms lacking an existing encounter. No engine simulation."""
import random,collections
from immersion_furnishing import *
from whole_building_architecture import local_records
from apply_immersion_architecture import comps
THEME={'blacksite':('mon_zombie_scientist','mon_zombie_hazmat'),'plant':('mon_zombie','mon_zombie_tough'),'shipyard':('mon_zombie','mon_zombie'),'shelter':('mon_zombie','mon_zombie_soldier'),'evacuation':('mon_zombie','mon_zombie_soldier'),'industrial':('mon_zombie','mon_zombie_tough'),'default':('mon_zombie','mon_zombie')}
STORY={'blacksite':'CONTAINMENT OFFLINE. DO NOT RESTART.','plant':'STOP LINE — FINAL SHIFT CANCELLED','shipyard':'LAST CREW ASHORE. SECURE THE DOCK.','shelter':'KEEP THE BACKUP SUPPLIES SEALED','evacuation':'ASSEMBLY POINT MOVED','default':'WE LEFT THROUGH THE SERVICE EXIT'}
def repair_and_enrich(T,F,objects,profile,seed,vehicles):
    rng=random.Random(seed);old_count=0;added=0;repaired=0;story=0
    # Scripted positions are occupied reservations, including ranges.
    reserved=set(vehicles);spawn=set()
    for (cx,cy),o in objects.items():
        for kind,records in o.items():
            if not kind.startswith('place_') or not isinstance(records,list):continue
            for a in records:
                if not isinstance(a,dict) or 'x' not in a or 'y' not in a:continue
                ps={(cx*24+x,cy*24+y) for x in ranges(a['x']) for y in ranges(a['y'])}
                reserved.update(ps)
                if kind in ('place_monster','place_monsters'):spawn.update(ps);old_count+=1
    valid={p for p,t in T.items() if pass_t(t) and pass_f(F.get(p)) and p not in vehicles and 'door' not in t and not transition(t)}
    for (cx,cy),o in objects.items():
        chunk=rect(cx*24,cy*24,cx*24+23,cy*24+23)
        if chunk&vehicles:continue
        free=valid&chunk-reserved
        for kind in ('place_monster','place_monsters'):
            for a in o.get(kind,[]):
                if not isinstance(a.get('x'),int) or not isinstance(a.get('y'),int):continue
                pos=cx*24+a['x'],cy*24+a['y']
                if pos in valid:continue
                opts=[p for p in free if indoor(T[p])] or list(free)
                if not opts:continue
                p=min(opts,key=lambda p:(abs(p[0]-pos[0])+abs(p[1]-pos[1]),p))
                a.update(x=p[0]-cx*24,y=p[1]-cy*24);free.remove(p);reserved.add(p);spawn.add(p);repaired+=1
    # Sparse encounter additions, preserving all legacy records and rarity.
    # No new monsters on roofs, controlled NPC camps, vehicle chunks or water.
    if profile=='camp':return {'encounters_before':old_count,'encounters_added':0,'encounters_repaired':repaired,'stories_added':0}
    rooms=sorted(comps({p for p,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t}),key=lambda r:min(r))
    limit=max(1,min(10,sum(map(len,rooms))//220+1))
    for room in rooms:
        if len(room)<30 or room & spawn or not any(p in F for p in room):continue
        if added>=limit:break
        avail=sorted(room&valid-reserved-set(F))
        if not avail:continue
        p=rng.choice(avail);coord=p[0]//24,p[1]//24
        if coord not in objects:continue
        o=objects[coord]
        if any(o.get(k) for k in ('place_npcs','place_vehicles','faction_owner')):continue
        monster=rng.choice(THEME.get(profile,THEME['default']))
        o.setdefault('place_monster',[]).append({'monster':monster,'x':p[0]%24,'y':p[1]%24,'chance':85 if profile=='blacksite' else 60,'one_or_none':True})
        spawn.add(p);reserved.add(p);added+=1
        if story==0 and not o.get('place_graffiti') and rng.random()<.35:
            notes=[q for q in avail if q!=p and q[0]//24==coord[0] and q[1]//24==coord[1]]
            if notes:
                q=rng.choice(notes);o.setdefault('place_graffiti',[]).append({'x':q[0]%24,'y':q[1]%24,'text':STORY.get(profile,STORY['default'])});story+=1
    return {'encounters_before':old_count,'encounters_added':added,'encounters_repaired':repaired,'stories_added':story}
