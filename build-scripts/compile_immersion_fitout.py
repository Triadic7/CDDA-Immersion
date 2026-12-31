#!/usr/bin/env python3
"""Whole-building compiler for existing overmap specials. No engine dependency.

Existing special footprints, transition coordinates, explicit gameplay payloads
and existing named variants are the source of truth. New fitouts are authored in
absolute floor coordinates before being encoded as 24x24 chunks.
"""
import argparse,collections,copy,hashlib,json,re
from pathlib import Path
from immersion_furnishing import *
from apply_immersion_architecture import MODS,encode
from benchmark_architecture import save,tower_floor,black_floor,VARIANTS,T_PREFIX,B_PREFIX
from whole_building_architecture import floor_groups,program
from immersion_encounters import repair_and_enrich
from immersion_variant_scope import scoped_groups
ROOT=HERE
def stable(*parts):return int.from_bytes(hashlib.sha256(repr(parts).encode()).digest()[:8],'big')
def profile_for(mod,name,z):
    if mod=='lost_prototypes':return 'shelter' if 'shelter' in name else 'blacksite' if any(k in name for k in ('blacksite','research','bio','lab','prototype')) else 'industrial'
    if mod=='megastructures' and 'auto' in name:return 'plant'
    if mod=='aquatic_expansion':return 'shipyard'
    if mod in ('modern_homes','better_interiors') or any(k in name for k in ('residential','apartments','cottage','ranch','home','motel','hotel')):return 'residential'
    if mod in ('survivor_camp_plus','specialist_survivors'):return 'camp'
    if mod=='last_evacuation':return 'evacuation'
    if mod in ('renewable_industry','vehicle_engineering_expanded','underground_expansion'):return 'industrial'
    p=program(mod,name,z)
    return {'factory':'plant','industrial':'industrial','workshop':'industrial','lab':'blacksite','corporate':'corporate','parking':'industrial','harbor':'shipyard','security':'evacuation','shelter':'shelter','retail':'retail','dining':'retail','public':'corporate','residential':'residential','medical':'blacksite','archive':'corporate','recreation':'retail'}.get(p,'corporate')
ROLE_MAP={'apartment':'living','lounge':'living','lobby':'living','penthouse':'living','suite':'living','library':'living','bed':'bedroom','bedroom':'bedroom','bath':'washroom','wash':'washroom','kitchen':'kitchen','dining':'mess','cafe':'mess','gym':'recreation','recreation':'recreation','utility':'electrical','utilities':'electrical','workshop':'workshop','storage':'stores','mail':'stores','security':'security','office':'office','conference':'meeting','lab':'lab','clinical':'clinic','specimen':'lab','containment':'containment','test':'containment','ward':'clinic','decon':'washroom','archive':'office','reception':'office'}
def explicit_roles(mod,name,z,i):
    """Use authored reference-driven architectural semantic tags where available."""
    if mod=='vertical_cataclysm' and re.fullmatch(T_PREFIX+r'_v[123]',name):
        v=int(name[-1])-1;bp=tower_floor(v,z,[6,7,5][v])
        r={p:ROLE_MAP.get(role,'skip') for p,role in bp.role.items()}
        if 2<=z<[6,7,5][v]:
            left,right=[(15,32),(18,34),(13,30)][v];split=[24,20,27][v]+z%2
            # Four explicitly authored suites; label at every tile, not by OMT.
            unit={p:f'{z}:{int(p[0]>=right)}:{int(p[1]>=split)}' for p in bp.t if p[0]<=left or p[0]>=right}
        else:unit={}
        return r,unit
    if mod=='lost_prototypes' and name==B_PREFIX:
        bp=black_floor(i,z);return {p:ROLE_MAP.get(role,'skip') for p,role in bp.role.items()},{}
    return {},{}
def path_ok(T,F,old):
    new=connectivity(T,F);labels={p:i for i,c in enumerate(new) for p in c}
    return all(len({labels[p] for p in c if p in labels})<=1 for c in old)
def replan(T,F,fixed,protected,profile,seed):
    """Add a purpose-specific side room in a large non-benchmark room.

    Use an offset full-span partition with two doors when sufficient area
    exists; reserve fixture, encounter, vertical, vehicle and loot positions.
    Don't subdivide assembly/harbor work halls or exterior surfaces.
    """
    if profile not in ('residential','shelter','corporate','blacksite','camp','retail'):return 0
    rng=random.Random(seed);count=0
    for room in sorted(comps({p for p,t in T.items() if indoor(t) and pass_t(t) and 'door' not in t}),key=lambda c:min(c)):
        if len(room)<115 or len(room)>550:continue
        x0,y0,x1,y1=bounds(room)
        if min(x1-x0,y1-y0)<7 or len(room)<.74*(x1-x0+1)*(y1-y0+1):continue
        axis=0 if x1-x0>y1-y0 else 1
        lo,hi=(x0,x1) if axis==0 else (y0,y1)
        candidates=list(range(lo+4,hi-3));rng.shuffle(candidates)
        candidates.sort(key=lambda n:abs(n-(lo+(hi-lo)*(.36 if seed%2 else .64))))
        for pos in candidates:
            line=sorted(p for p in room if p[axis]==pos)
            if len(line)<7 or any(p in fixed or p in protected for p in line):continue
            cross=1-axis
            if any(line[j+1][cross]-line[j][cross]!=1 for j in range(len(line)-1)):continue
            ends=[list(line[0]),list(line[-1])];ends[0][cross]-=1;ends[1][cross]+=1
            if any(pass_t(T.get(tuple(p))) for p in ends):continue
            wall='t_concrete_wall' if profile in ('blacksite','shelter') else 't_wall';door='t_door_metal_c' if profile in ('blacksite','shelter') else 't_door_c'
            snapshot={p:(T[p],F.get(p)) for p in line};old=connectivity(T,F)
            for k,p in enumerate(line):
                T[p]=door if k in {len(line)//3,2*len(line)//3} else wall;F.pop(p,None)
            if path_ok(T,F,old):
                # Protect new doors and their approaches from furnishings.
                for p in line:
                    if T[p]==door:protected.update({p,*neighbors(p)})
                count+=1;break
            for p,(t,f) in snapshot.items():
                T[p]=t
                if f:F[p]=f
    return count
def shipyard_service_annexes(T,F,fixed,protected,seed):
    """Enclose selected previously empty paved service lots as asymmetric
    maritime maintenance bays. Stay inside each 24x24 OMT and preserve all
    shoreline, vehicles and scripted records; keep two open approach sides."""
    rng=random.Random(seed);old=connectivity(T,F);roles={};created=0
    x0,y0,x1,y1=bounds(T)
    candidates=[(x,y) for y in range(y0+2,y1-8,2) for x in range(x0+2,x1-10,2) if x%24<=14 and y%24<=15]
    rng.shuffle(candidates)
    for x,y in candidates:
        if created>=3:break
        # L-shaped annex, varying left/right cut-out by full-floor seed.
        footprint=rect(x,y,x+8,y+6)
        notch=rect(x if seed%2 else x+6,y+4,x+2 if seed%2 else x+8,y+6)
        footprint-=notch
        buffer=rect(x-1,y-1,x+9,y+7)
        if not all(T.get(p) in ('t_pavement','t_pavement_y') for p in buffer):continue
        if footprint & (fixed|protected|set(F)):continue
        wall={p for p in footprint if any(n not in footprint for n in neighbors(p))}
        doors={(x+4,y),(x+4,y+6)}
        if not doors<=wall:continue
        snapshot={p:T[p] for p in footprint}
        for p in footprint:T[p]='t_door_metal_c' if p in doors else 't_concrete_wall' if p in wall else 't_thconc_floor'
        if not path_ok(T,F,old):
            T.update(snapshot);continue
        # Seed functional anchors; they are semantic hints for the room solver.
        inner=sorted(footprint-wall)
        for p in inner:roles[p]=['engine','rigging','welding'][created]
        for p in doors:protected.update({p,*neighbors(p)})
        created+=1
    return roles,created
def selected_groups(mod,entries):
    """Resolve current ordinary row maps and the existing blacksite nested plan."""
    scoped=list(scoped_groups(mod,entries));scoped_names={n for n,z,opts,l in scoped}
    yield from scoped
    groups=floor_groups(mod,entries)
    for name,z,level in groups:
        if name in scoped_names:continue
        yield name,z,[[ (coord,k,es[i%len(es)]['object']) for coord,(k,es) in sorted(level.items())] for i in range(max(len(es) for k,es in level.values()))],level
    if mod!='lost_prototypes':return
    by_id={e.get('om_terrain'):e for e in entries if isinstance(e.get('om_terrain'),str)}
    nests={e.get('nested_mapgen_id'):e['object'] for e in entries if isinstance(e.get('nested_mapgen_id'),str)}
    sp=next(s for s in json.loads((ROOT/'data/mods'/mod/'overmap_special.json').read_text(encoding='utf-8')) if s['id']==B_PREFIX)
    floors=collections.defaultdict(list)
    for e in sp['overmaps']:
        k=e['overmap'].removesuffix('_north')
        if k in by_id:
            x,y,z=e['point'];floors[z].append(((x,y),k,by_id[k]['object']))
    for z,ls in sorted(floors.items()):
        yield B_PREFIX,z,[[ (coord,k,nests[o['place_nested'][0]['chunks'][0]['cases'][v]]) for coord,k,o in ls] for v in VARIANTS],None
def compile_one(mod,name,z,i,selected,building):
    objs={p:o for p,k,o in selected}
    # Encoder only accepts explicit terrains/furniture. Preserve special maps
    # with weighted symbols, palettes, nested composition or construction updates.
    for o in objs.values():
        if o.keys()&{'palettes','mapping','place_nested','rotation'}:return {'skip':'dynamic mapgen'}
        t,f=decode(o)
        if any(not isinstance(v,str) or v not in DEFS for v in list(t.values())+list(f.values())):return {'skip':'unsupported map symbols'}
    T,F,fixed,protected,vehicles=grid_load(objs)
    BT=T.copy();BF=F.copy();old=connectivity(T,F);seed=stable(mod,name,z,i)
    prof=profile_for(mod,name,z);roles,units=explicit_roles(mod,name,z,i)
    # Never replan reference-driven tower/blacksite, only refurnish their rooms.
    partitions=0 if roles else replan(T,F,fixed,protected,prof,seed)
    if mod=='aquatic_expansion' and 'shipyard' in name and z==0:
        annex_roles,annex_count=shipyard_service_annexes(T,F,fixed,protected,seed);roles.update(annex_roles);partitions+=annex_count
    FF,stats,metrics=simulate(T,F,fixed,protected,prof,seed=seed,roles=roles,units=units,building=building)
    if metrics.get('rejected') or not path_ok(T,FF,old):return {'skip':'connectivity rejection','partitions_rejected':partitions}
    assert all(T[p]==BT[p] for p in BT if transition(BT[p]))
    assert all(FF.get(p)==BF.get(p) for p in fixed)
    for (cx,cy),o in objs.items():
        if any(p in vehicles for p in rect(cx*24,cy*24,cx*24+23,cy*24+23)):continue
        t,f=decode(o);nt={p:T[cx*24+p[0],cy*24+p[1]] for p in t};nf={p:FF[cx*24+p[0],cy*24+p[1]] for p in t if (cx*24+p[0],cy*24+p[1]) in FF}
        if nt!=t or nf!=f:encode(nt,nf,24,24,o)
    encounters={} if name.startswith(T_PREFIX) or name==B_PREFIX else repair_and_enrich(T,FF,objs,prof,seed,vehicles)
    return {**encounters,'rooms':len(stats),'before':len(BF),'after':len(FF),'partitions':partitions,'profile':prof,'walk':metrics,'changed':T!=BT or FF!=BF,'custom_furniture':sorted({f for f in FF.values() if f.startswith('f_imm_')})}
def compile_mod(mod,write=True,filter_names=None):
    path=ROOT/'data/mods'/mod/'mapgen.json';entries=json.loads(path.read_text(encoding='utf-8'));report=[];building=collections.defaultdict(collections.Counter)
    groups=list(selected_groups(mod,entries))
    for name,z,opts,level in groups:
        if filter_names and not any(k in name for k in filter_names):continue
        for i,selected in enumerate(opts):
            if not selected:continue
            # Building-wide budgets use the same variant index across all floors.
            d=compile_one(mod,name,z,i,selected,building[name,i]);report.append({'name':name,'z':z,'variant':i,**d})
    if write:save(path,entries)
    return report
def main():
    p=argparse.ArgumentParser();p.add_argument('--mods',nargs='+',choices=MODS,required=True);p.add_argument('--names',nargs='+');p.add_argument('--report',type=Path,required=True);p.add_argument('--dry-run',action='store_true');args=p.parse_args()
    results={}
    for mod in args.mods:
        results[mod]=compile_mod(mod,not args.dry_run,args.names)
        r=results[mod];print(mod,'floor options',len(r),'changed',sum(x.get('changed',False) for x in r),'rooms',sum(x.get('rooms',0) for x in r),'partitions',sum(x.get('partitions',0) for x in r),'skips',collections.Counter(x.get('skip') for x in r if 'skip'in x),flush=True)
        args.report.write_text(json.dumps(results,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
