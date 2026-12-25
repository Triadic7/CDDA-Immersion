#!/usr/bin/env python3
"""Compile the authored room catalogue to nested JSON and reusable fitout metadata."""
import collections
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[1]
CORE = ROOT / "data/mods/immersion_furniture_core"
CATALOG = pathlib.Path(__file__).with_name("immersion_room_catalog.txt")
MANIFEST = pathlib.Path(__file__).with_name("immersion_room_manifest.json")

def dump(path, value):
    path.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n")

def slug(s):
    return re.sub(r"[^a-z0-9]+", "_", s.lower()).strip("_")

# Ordered anchors have a meaning: e.g. for a lounge, seat, coffee table, accent
# seat, media unit, lamp. Coordinates deliberately change grouping, not just rotation.
# 7x7 footprint with a clear outer ring allowing any doorway alignment.
# Four layouts per pattern: grouped island, offset cluster, multiple zones, wall + island.
SHAPES = {
    "lounge": [(2,4),(3,2),(4,4),(2,1),(5,5),(1,1),(5,1)],
    "cinema": [(2,4),(3,1),(4,4),(2,3),(5,1),(1,5),(5,5)],
    "bed": [(2,2),(1,2),(5,1),(5,2),(3,1),(1,5),(5,5)],
    "bunks": [(1,2),(5,2),(1,1),(5,1),(3,5),(1,5),(5,5)],
    "display": [(2,2),(4,2),(2,4),(4,4),(1,1),(5,1),(5,5)],
    "gallery": [(2,2),(4,2),(2,4),(4,4),(1,5),(5,1),(1,1)],
    "study": [(2,1),(2,2),(4,1),(5,4),(5,1),(1,5),(3,5)],
    "music": [(2,1),(2,4),(3,3),(5,1),(5,4),(1,5),(5,5)],
    "garden": [(1,1),(5,1),(1,5),(3,3),(4,4),(3,5),(5,5)],
    "entry": [(1,1),(5,1),(5,2),(1,5),(5,5),(2,1),(4,1)],
    "dining": [(2,3),(3,3),(4,3),(1,1),(5,1),(3,2),(3,4)],
    "kitchen": [(1,1),(2,1),(3,1),(4,1),(5,1),(2,4),(3,4)],
    "island": [(1,1),(2,1),(3,1),(4,1),(3,3),(5,1),(4,3)],
    "storage": [(1,1),(2,1),(4,1),(5,1),(1,4),(2,4),(5,4)],
    "bath": [(1,1),(5,1),(1,4),(5,4),(4,1),(2,1),(5,5)],
    "utility": [(1,1),(2,1),(4,1),(5,1),(5,4),(1,4),(2,4)],
    "office": [(2,2),(2,3),(4,2),(5,1),(1,1),(5,4),(1,5)],
    "reception": [(3,2),(4,2),(1,4),(5,4),(1,1),(5,1),(3,4)],
    "meeting": [(3,3),(2,3),(4,3),(5,1),(1,1),(3,2),(3,4)],
    "workshop": [(2,1),(4,1),(2,4),(4,4),(5,1),(1,1),(5,5)],
    "lab": [(2,2),(4,1),(4,4),(2,4),(1,1),(5,5),(5,1)],
    "containment": [(2,1),(4,1),(3,4),(1,1),(5,1),(1,5),(5,5)],
    "control": [(2,1),(3,1),(4,1),(3,2),(5,4),(1,4),(1,1)],
    "clinical": [(3,3),(4,3),(4,2),(1,1),(5,1),(2,3),(5,4)],
    "ward": [(2,2),(3,2),(4,2),(5,2),(1,1),(2,4),(4,4)],
    "machine": [(2,2),(4,2),(2,4),(4,4),(5,1),(1,1),(3,1)],
    "assembly": [(2,2),(3,2),(4,2),(2,4),(4,4),(1,1),(5,1)],
    "deck": [(1,1),(5,1),(1,3),(5,3),(3,5),(1,5),(5,5)],
    "checkout": [(2,2),(4,2),(1,4),(5,4),(5,1),(1,1),(3,4)],
    "checkpoint": [(2,2),(4,2),(5,3),(1,4),(5,5),(1,1),(5,1)],
    "arcade": [(1,1),(3,1),(5,1),(1,4),(5,4),(3,4),(3,2)],
    "games": [(3,3),(1,1),(2,1),(5,1),(5,4),(1,4),(4,4)],
    "fitness": [(2,2),(4,2),(3,1),(1,4),(5,4),(1,1),(5,1)],
}

# Profiles deliberately use existing vanilla groups. These are not new mechanics.
PROFILES = {
    "luxury_residential": ("t_imm_light_warm_room","livingroom","mon_zombie"),
    "everyday_residential": ("t_imm_light_warm_room","bedroom","mon_zombie"),
    "kitchens_and_food": ("t_imm_light_warm_room","kitchen","mon_zombie"),
    "sanitation_and_service": ("t_imm_light_clinical_gray","cleaning","mon_zombie"),
    "corporate": ("t_imm_light_office","office","mon_zombie"),
    "research": ("t_imm_light_lab","lab_glassware","mon_zombie_scientist"),
    "clinical": ("t_imm_light_clinical","hospital_lab","mon_zombie"),
    "precision_industry": ("t_imm_light_industrial","tools_workshop","mon_zombie"),
    "production_and_utilities": ("t_imm_light_industrial","tools_workshop","mon_zombie"),
    "maritime": ("t_imm_light_maritime","tools_workshop","mon_zombie_swimmer"),
    "retail_and_hospitality": ("t_imm_light_office","office","mon_zombie"),
    "security_and_response": ("t_imm_light_office","office","mon_zombie_soldier"),
    "recreation_and_public": ("t_imm_light_warm_room","livingroom","mon_zombie"),
    "outdoor_and_transitional": (None,"hardware","mon_zombie"),
    "survivor_and_rural": ("t_imm_light_warm_room","bedroom","mon_zombie"),
}
# Explicit neighboring functions serve the offline building planner.
ADJACENCY = {
    "bed":["bath","lounge","display"],"bunks":["bath","dining","storage"],
    "lounge":["kitchen","dining","bed","study"],"kitchen":["dining","storage","island"],
    "island":["dining","storage"],"dining":["kitchen","lounge"],"bath":["bed","ward","entry"],
    "lab":["containment","control","storage","bath"],"containment":["control","lab","checkpoint"],
    "clinical":["ward","lab","reception"],"ward":["clinical","bath"],"assembly":["storage","workshop","machine"],
    "machine":["utility","control","workshop"],"workshop":["storage","machine"],"deck":["machine","control"],
    "office":["meeting","reception","storage"],"reception":["office","entry","checkout"],
    "checkpoint":["control","entry","storage"],"control":["utility","checkpoint","lab"],
    "storage":["workshop","kitchen","lab"],"utility":["machine","control","entry"],
}
# Four authored changes to each footprint: shifted group, widened setup, separate
# supporting zone, and denser seating/workstation zone. The distance between
# related anchor fixtures is kept small.
def arrangement(shape, variant):
    base=SHAPES[shape]
    if variant==0: return base[:]
    if variant==1:
        return [(x+1 if x<=2 else x,y) for x,y in base] if len(set((x+1 if x<=2 else x,y) for x,y in base))==len(base) else [(x,y+1 if y<=3 else y) for x,y in base]
    if variant==2:
        return [(x,y+2 if y<=2 else y) for x,y in base[:2]]+base[2:]
    return [(6-y,x) if i<3 else (x,y) for i,(x,y) in enumerate(base)]

def unique_positions(points, variant):
    used=set();out=[]
    for x,y in points:
        candidates=sorted(((i,j) for j in range(1,6) for i in range(1,6) if (i,j) not in used),key=lambda p:(abs(p[0]-x)+abs(p[1]-y),(p[0]+p[1]+variant)%5,p))
        out.append(candidates[0]);used.add(candidates[0])
    return out

# Scenes intentionally use graffiti and fields only on walkable tiles; no generic
# condition-based substitutions. Each collection has four different narratives.
SCENES = [
 ["THE LIFT IS DEAD","WE LEFT THROUGH THE STAIRS","DO NOT OPEN THE PENTHOUSE","ROOM SERVICE NEVER CAME"],
 ["BACK IN FIVE MINUTES","KEEP THE CHILDREN QUIET","WE TOOK THE WATER","THE NEIGHBORS ARE GONE"],
 ["KITCHEN CLOSED","FOOD FOR THE NIGHT SHIFT","LAST DELIVERY CANCELLED","KEEP THE FREEZER SHUT"],
 ["NO RUNNING WATER","CLEAN SIDE ONLY","SHOWERS OUT OF ORDER","SUPPLIES IN THE CLOSET"],
 ["ALL STAFF EVACUATE","MEETING CANCELLED","LAST PERSON LOCK UP","USE THE SERVICE EXIT"],
 ["SAMPLES UNACCOUNTED FOR","OBSERVATION ONLY","CONTAINMENT COMPROMISED","DO NOT RESTART THE TEST"],
 ["TRIAGE OVERFLOW","PATIENTS MOVED DOWNSTAIRS","KEEP THIS AREA STERILE","NO MORE BEDS"],
 ["ISOLATE THE MACHINE","SHIFT CHANGE CANCELLED","TOOL CHECK INCOMPLETE","DO NOT ENERGIZE"],
 ["LINE STOPPED","POWER FAILURE","PRESSURE NOT NORMAL","FINAL INSPECTION PENDING"],
 ["LAST CREW ASHORE","MOORING LINE FAILED","PUMPS OFFLINE","DO NOT START ENGINE"],
 ["STORE CLOSED","REFUNDS CANCELLED","STAFF EXIT ONLY","LAST CUSTOMER LEFT"],
 ["CHECKPOINT CLOSED","NO CLEARANCE","RELIEF TEAM MISSING","HOLD THIS DOOR"],
 ["SHOW CANCELLED","LAST GAME PLAYED","EVACUATION ANNOUNCED","WAITING FOR TRANSPORT"],
 ["ROOF ACCESS CLOSED","WAIT AT THE SHELTER","WATER COLLECTION HERE","LAST BUS CANCELLED"],
 ["SUPPLIES FOR EVERYONE","SLEEP IN SHIFTS","KEEP THE GATE SHUT","DO NOT ABANDON THE SICK"],
]
def canonical(coords):
    rotations=[]
    for _ in range(4):
        rotations.append(tuple(sorted(tuple(v) for v in coords)))
        coords=[(6-y,x,f) for x,y,f in coords]
    return min(rotations)

def main():
    furniture=[o["id"] for o in json.loads((CORE/"furniture.json").read_text())]
    collection=None; rooms=[]; templates=[]; scenes=[]; counts=collections.Counter()
    for line in CATALOG.read_text().splitlines():
        if line.startswith("["):collection=line[1:-1];continue
        if not line or line.startswith("#"):continue
        name,shape,indices=line.split("|"); ids=[furniture[int(x)] for x in indices.split()]
        light,loot,monster=PROFILES[collection]
        # Shape-specific loot where supported.
        loot={"kitchen":"kitchen","island":"kitchen","bath":"cleaning","bed":"bedroom","study":"homebooks","office":"office","lounge":"livingroom"}.get(shape,loot)
        rid=slug(name);layouts=[]
        for v in range(4):
            pos=unique_positions(arrangement(shape,v),v)
            # Ensure all 4 arrangements are genuinely different even for short anchor lists.
            if v and pos[:len(ids)] in [ [(x,y) for x,y,_ in prev["furniture"][:len(ids)]] for prev in layouts ]:
                # Move a supporting fixture to a separate reachable niche.
                existing={tuple((x,y) for x,y,_ in prev["furniture"][:len(ids)]) for prev in layouts}
                for candidate in [(1,5),(5,5),(1,4),(5,4),(3,5),(5,3),(1,3),(3,1)]:
                    new=pos[:]; new[len(ids)-1]=candidate
                    new=unique_positions(new,v)
                    if tuple(new[:len(ids)]) not in existing:
                        pos=new;break
            coords=[(x,y,f) for (x,y),f in zip(pos,ids)]
            # Repeated matching fixtures support the function, not random density.
            if shape in {"meeting","dining","ward","bunks","assembly","fitness","arcade"} and len(ids)<len(pos):
                x,y=pos[len(ids)];coords.append((x,y,ids[0 if shape in {"ward","bunks","assembly","fitness","arcade"} else 2]))
            # A variant must remain different even after rotating its footprint.
            previous={canonical(l["furniture"]) for l in layouts}
            if canonical(coords) in previous:
                x,y,f=coords[-1]
                reserved={(a,b) for a,b,_ in coords[:-1]}
                for a,b in sorted(((a,b) for a in range(1,6) for b in range(1,6) if (a,b) not in reserved),key=lambda p:(abs(p[0]-x)+abs(p[1]-y),p)):
                    changed=coords[:-1]+[(a,b,f)]
                    if canonical(changed) not in previous:coords=changed;break
            assert canonical(coords) not in previous
            occupied={(x,y) for x,y,f in coords}
            free=[(x,y) for y in range(1,6) for x in range(1,6) if (x,y) not in occupied]
            lamp=min(free,key=lambda p:abs(p[0]-3)+abs(p[1]-3))
            spawn=max(free,key=lambda p:abs(p[0]-lamp[0])+abs(p[1]-lamp[1]))
            rows=[list("."*7) for _ in range(7)]; mapping={}
            for k,(x,y,f) in enumerate(coords):
                ch=chr(65+k);rows[y][x]=ch;mapping[ch]=f
            obj={"mapgensize":[7,7],"rows":["".join(r) for r in rows],"furniture":mapping}
            # Loot near the primary fixture; don't put a guaranteed monster into a tiny nested room.
            x,y,_=coords[0]
            obj["place_items"]=[{"item":loot,"x":x,"y":y,"chance":25}]
            if light:
                rows[lamp[1]][lamp[0]]="L";obj["rows"]=["".join(r) for r in rows];obj["terrain"]={"L":light}
            obj["place_monster"]=[{"monster":monster,"x":spawn[0],"y":spawn[1],"chance":20,"one_or_none":True}]
            key=f"imm_arch_{rid}_{v+1}"
            templates.append({"type":"mapgen","method":"json","nested_mapgen_id":key,"object":obj})
            layouts.append({"id":key,"furniture":coords,"light":list(lamp) if light else None,"spawn":list(spawn)})
        rooms.append({"id":rid,"name":name,"collection":collection,"shape":shape,"adjacent":ADJACENCY.get(shape,["entry","storage"]),"light":light,"loot":loot,"monster":monster,"layouts":layouts})
        counts[collection]+=1
    for (collection,profile),texts in zip(PROFILES.items(),SCENES):
        for v,message in enumerate(texts):
            x,y=[(1,2),(3,1),(3,4),(5,3)][v]
            obj={"mapgensize":[7,7],"place_graffiti":[{"x":x,"y":y,"text":message}]}
            if collection in {"research","clinical","security_and_response","survivor_and_rural"} and v in {2,3}:
                obj["place_fields"]=[{"field":"fd_blood","x":x,"y":y,"intensity":1}]
            scenes.append({"type":"mapgen","method":"json","nested_mapgen_id":f"imm_scene_{collection}_{v+1}","object":obj})
    allused={f for r in rooms for l in r["layouts"] for _,_,f in l["furniture"]}
    assert len(rooms)==150 and len(templates)==600 and len(counts)==15 and len(scenes)==60
    assert allused==set(furniture),set(furniture)-allused
    dump(CORE/"architectural_rooms.json",templates)
    dump(CORE/"architectural_scenes.json",scenes)
    dump(MANIFEST,{"rooms":rooms,"collections":dict(counts),"arrangements":{k:[unique_positions(arrangement(k,v),v) for v in range(4)] for k in SHAPES},"scenes":scenes})
    print(f"{len(rooms)} room types, {len(templates)} layouts, {len(counts)} collections, {len(SHAPES)*4} arrangements, {len(scenes)} scenes, {len(allused)} furniture IDs")

if __name__=="__main__": main()
