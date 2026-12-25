#!/usr/bin/env python3
"""Whole-floor tower partitions and dedicated manufacturing/staging fixtures.

Run after apply_immersion_architecture.py. Keeps prior placements and preserves
the boundary of each connected building footprint, not the artificial interior
24-tile seam between deterministic tower chunks.
"""
import collections
import json
import random
import re
import subprocess
from apply_immersion_architecture import (
    BASE,ROOT,DEFS,encode,indoor,pass_t,pass_f,comps,walk,connectivity,
    protected_points,bounds,fit,collections_for,neighbors
)
def read(mod):
    p=ROOT/'data/mods'/mod/'mapgen.json'
    return p,json.loads(p.read_text())
def save(p,entries):
    p.write_text('[\n'+',\n'.join('  '+json.dumps(e,ensure_ascii=False,separators=(',',':')) for e in entries)+'\n]\n')
def decode(o):
    rows=o['rows'];t=o.get('terrain',{});f=o.get('furniture',{})
    return ({(x,y):t.get(c,o.get('fill_ter')) for y,r in enumerate(rows) for x,c in enumerate(r)},
            {(x,y):f[c] for y,r in enumerate(rows) for x,c in enumerate(r) if c in f and f[c]!='f_null'})
def original(mod):
    p='data/mods/'+mod+'/mapgen.json'
    return {str(v.get('om_terrain')):v for v in json.loads(subprocess.check_output(['git','show',BASE+':'+p],cwd=ROOT))}
def safe_points(o):
    # Unlike protected_points, interior seams of a complete deterministic floor
    # may change. Actual user/quest placements and vertical transitions may not.
    p=protected_points(o,24,24)
    for x,y in list(p):
        if x in {0,23} or y in {0,23}:p.remove((x,y))
    for k,l in o.items():
        if not k.startswith('place_') or not isinstance(l,list):continue
        for a in l:
            if isinstance(a,dict) and isinstance(a.get('x'),int) and isinstance(a.get('y'),int):p.add((a['x'],a['y']))
    return p

def split_whole(c,T,F,protected,oldwalk,rng):
    if len(c)<65:return False
    x0,y0,x1,y1=bounds(c); candidates=[]
    for axis in [0,1]:
        lo,hi=(x0,x1) if axis==0 else (y0,y1)
        if hi-lo<7:continue
        for k in range(lo+3,hi-2):
            line=sorted(p for p in c if p[axis]==k)
            # A line through multiple disjoint sections is split into individual runs.
            for run in comps(line):
                if len(run)<5 or run&protected:continue
                a=min(run);b=max(run)
                ends=[(a[0],a[1]-1),(b[0],b[1]+1)] if axis==0 else [(a[0]-1,a[1]),(b[0]+1,b[1])]
                if any(p not in T or pass_t(T[p]) for p in ends):continue
                if any(str(F.get(p,'')).startswith('f_ec_') for p in run):continue
                left=sum(p[axis]<k for p in c);right=sum(p[axis]>k for p in c)
                if min(left,right)<18:continue
                candidates.append((abs(left-right)+rng.random()*12,run))
    for _,line in sorted(candidates,key=lambda v:v[0]):
        d=sorted(line)[len(line)//2]
        before={p:(T[p],F.get(p)) for p in line}
        for p in line:
            T[p]='t_door_c' if p==d else 't_wall';F.pop(p,None)
        if connectivity(oldwalk,T,F):return True
        for p,(t,f) in before.items():
            T[p]=t
            if f:F[p]=f
    return False

def tower():
    mod='vertical_cataclysm';p,entries=read(mod);base=original(mod)
    groups=collections.defaultdict(list)
    for e in entries:
        m=re.fullmatch(r'(ec_vc_residential_v\d+)_(\d+)_(\d+)_z(\d+)',str(e.get('om_terrain')))
        if m and int(m[4])>0:groups[(m[1],int(m[4]))].append((int(m[2]),int(m[3]),e))
    count=partitions=0;stats=collections.Counter()
    for (kind,z),chunk in sorted(groups.items()):
        T={};F={};protected=set();baselineT={};baselineF={};lookup={}
        # Every chunk is deterministic in these special variants. Roofs and incomplete
        # component floors are not modified.
        if len({(x,y) for x,y,_ in chunk})!=len(chunk):continue
        for cx,cy,e in chunk:
            o=e['object'];old=base[str(e['om_terrain'])]['object']
            if o.get('place_vehicles'):break
            t,f=decode(o);bt,bf=decode(old);lookup[cx,cy]=o
            shift=lambda q:(q[0]+24*cx,q[1]+24*cy)
            T.update({shift(q):v for q,v in t.items()});F.update({shift(q):v for q,v in f.items()})
            baselineT.update({shift(q):v for q,v in bt.items()});baselineF.update({shift(q):v for q,v in bf.items()})
            protected.update(shift(q) for q in safe_points(o))
        else:
            if not any(indoor(t) for t in T.values()):continue
            # Retain outer footprint and old vertical transitions. Remove only
            # partitions freshly inserted by the chunk pass: rebuild across seams.
            protected.update(q for q in T if any(n not in T for n in neighbors(q)))
            protected.update(q for q,t in baselineT.items() if any(k in str(t) for k in ['stairs','elevator','open_air','window','roof']))
            for q,t in baselineT.items():
                if indoor(t) and T[q] in {'t_wall','t_door_c'} and q not in protected:
                    T[q]=t;F.pop(q,None)
            oldwalk=comps(walk(T,F))
            rng=random.Random(kind+str(z))
            for _ in range(4):
                changed=False
                for c in comps({q for q,t in T.items() if indoor(t)}):
                    if split_whole(c,T,F,protected,oldwalk,rng):
                        changed=True;partitions+=1
                if not changed:break
            used=set();prev=None;newplacements={}
            for c in sorted(comps({q for q,t in T.items() if indoor(t)}),key=lambda c:(bounds(c)[1],bounds(c)[0])):
                prev=fit(c,T,F,collections_for(mod,kind),rng,protected,mod,kind,used,prev,oldwalk,stats,newplacements)
            assert connectivity(oldwalk,T,F)
            for key,records in newplacements.items():
                for record in records:
                    cx,cy=record['x']//24,record['y']//24
                    record=record|{'x':record['x']%24,'y':record['y']%24}
                    lookup[cx,cy].setdefault(key,[]).append(record)
            for (cx,cy),o in lookup.items():
                t={(x,y):T[(x+24*cx,y+24*cy)] for y in range(24) for x in range(24)}
                f={(x,y):F[(x+24*cx,y+24*cy)] for y in range(24) for x in range(24) if (x+24*cx,y+24*cy) in F}
                encode(t,f,24,24,o)
            count+=1
    save(p,entries);print('whole residential floors',count,'full partitions',partitions,'fitouts',stats['room fitouts'])
def industry():
    p,entries=read('megastructures');lines=pinball=0
    for i,e in enumerate(entries):
        label=str(e.get('om_terrain'));o=e.get('object',{})
        if not o.get('rows') or o.get('place_vehicles'):continue
        T,F=decode(o);protected=protected_points(o,24,24);oldwalk=comps(walk(T,F))
        if 'ec_ms_auto_' in label and label.endswith('_z0'):
            candidates=[]
            for y in range(3,20):
                for x in range(3,15):
                    region={(a,b) for a in range(x-1,x+8) for b in range(y-2,y+3)}
                    if all(q in T and indoor(T[q]) and q not in protected and not str(F.get(q,'')).startswith('f_ec_') for q in region):
                        candidates.append((x,y,region))
            rng=random.Random(label)
            rng.shuffle(candidates)
            for x,y,region in candidates[:15]:
                # Production line with feed, repeated adjacent roller sections,
                # control panel and a pair of automated assembly stations.
                newF=F.copy()
                for q in region:newF.pop(q,None)
                for dx in range(7):newF[x+dx,y]='f_imm_roller_conveyor_segment'
                newF[x-1,y]='f_imm_conveyor_drive_unit'
                newF[x+2,y-1]=newF[x+5,y-1]='f_imm_automated_assembly_arm'
                newF[x+6,y+2]='f_imm_machinery_control_panel'
                newF[x+1,y+2]='f_imm_assembly_workbench'
                if connectivity(oldwalk,T,newF):
                    F=newF;lines+=1;encode(T,F,24,24,o);break
        if 'ec_ms_park_' in label and label.endswith('_z0'):
            arcade=[q for q,f in F.items() if f in {'f_imm_retro_arcade_cabinet','f_imm_modern_arcade_cabinet'}]
            for q in arcade:
                for n in neighbors(q):
                    if n not in protected and n not in F and indoor(T.get(n)):
                        F[n]='f_imm_pinball_machine'
                        if connectivity(oldwalk,T,F):
                            pinball+=1;encode(T,F,24,24,o);break
                        F.pop(n)
                else:continue
                break
    # If no arcade appeared in a park variant, set up an actual arcade grouping in a park interior.
    if not pinball:
        for e in entries:
            if 'ec_ms_park_' not in str(e.get('om_terrain')) or not str(e.get('om_terrain')).endswith('_z0'):continue
            o=e['object']
            if not o.get('rows') or o.get('place_vehicles'):continue
            T,F=decode(o);protected=protected_points(o,24,24);oldwalk=comps(walk(T,F))
            for q in sorted(T):
                if q in protected or not indoor(T[q]) or q in F:continue
                n=(q[0]+1,q[1])
                if n in protected or n in F or not indoor(T.get(n)):continue
                F[q]='f_imm_pinball_machine';F[n]='f_imm_retro_arcade_cabinet'
                if connectivity(oldwalk,T,F):
                    encode(T,F,24,24,o);pinball+=1;break
                F.pop(q);F.pop(n)
            if pinball:break
    save(p,entries);print('automobile assembly lines',lines,'pinball zones',pinball)
def laboratory():
    p,entries=read('lost_prototypes');n=0
    for e in entries:
        for k,t in e.get('object',{}).get('terrain',{}).items():
            if t=='t_reinforced_glass_lab':
                e['object']['terrain'][k]='t_imm_reinforced_glass_lab';n+=1
    save(p,entries)
    (p.parent/'architecture_terrain.json').write_text(json.dumps([{'type':'terrain','id':'t_imm_reinforced_glass_lab','copy-from':'t_reinforced_glass_lab','looks_like':'t_reinforced_glass'}],indent=2)+'\n')
    print('reinforced glass mapgen aliases',n)
def repair_tower_connectivity():
    """Reconnect a prior walk component across OMT seams with minimal tile repairs."""
    import heapq
    p,entries=read('vertical_cataclysm');base=original('vertical_cataclysm')
    groups=collections.defaultdict(list)
    for e in entries:
        m=re.fullmatch(r'(ec_vc_residential_v\d+)_(\d+)_(\d+)_z(\d+)',str(e.get('om_terrain')))
        if m and int(m[4])>0:groups[(m[1],m[4])].append((int(m[2]),int(m[3]),e))
    repairs=0;floors=0
    for name,parts in groups.items():
        T={};F={};BT={};BF={};protected=set()
        for cx,cy,e in parts:
            o=e['object'];t,f=decode(o);bt,bf=decode(base[str(e['om_terrain'])]['object'])
            for d,v in [(T,t),(F,f),(BT,bt),(BF,bf)]:
                d.update({(q[0]+24*cx,q[1]+24*cy):i for q,i in v.items()})
            protected.update((q[0]+24*cx,q[1]+24*cy) for q in safe_points(o))
        old=comps(walk(BT,BF))
        if connectivity(old,T,F):continue
        floors+=1
        for c in old:
            while True:
                current=comps(walk(T,F));labels={q:i for i,part in enumerate(current) for q in part}
                ids={labels[q] for q in c if q in labels}
                if len(ids)<=1:break
                start=min(ids);starts=[q for q in c if labels.get(q)==start]
                frontier=[(0,q) for q in starts];heapq.heapify(frontier)
                dist={q:0 for q in starts};prev={};target=None
                while frontier:
                    d,q=heapq.heappop(frontier)
                    if d!=dist[q]:continue
                    if q in labels and labels[q]!=start:target=q;break
                    for n in neighbors(q):
                        if n not in c or (n not in labels and n in protected):continue
                        nd=d+(n not in labels)
                        if nd<dist.get(n,10**9):
                            dist[n]=nd;prev[n]=q;heapq.heappush(frontier,(nd,n))
                if target is None:raise RuntimeError(('unrepairable tower seam',name))
                while target in prev:
                    if target not in labels:
                        T[target]=BT[target]
                        if target in BF:F[target]=BF[target]
                        else:F.pop(target,None)
                        repairs+=1
                    target=prev[target]
        assert connectivity(old,T,F),name
        for cx,cy,e in parts:
            t={(x,y):T[x+24*cx,y+24*cy] for y in range(24) for x in range(24)}
            f={(x,y):F[x+24*cx,y+24*cy] for y in range(24) for x in range(24) if (x+24*cx,y+24*cy) in F}
            encode(t,f,24,24,e['object'])
    save(p,entries);print('repaired whole-floor route tiles',repairs,'floors',floors)

if __name__=='__main__':
    tower();industry();laboratory();repair_tower_connectivity()
