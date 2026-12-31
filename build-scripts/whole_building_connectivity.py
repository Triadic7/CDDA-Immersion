#!/usr/bin/env python3
"""Join adjacent occupied wings across one/two-tile partition walls.

Only walls between indoor walkable components are considered. No exterior
water, roof, unique fixture, vehicle, staircase or terrain outside the existing
building fabric can be converted into a connecting passage.
"""
import json,collections
from whole_building_architecture import ROOT,MODS,floor_groups,build_grid,decode,save,encode,walk,comps,indoor,partition,neighbors,pass_t,pass_f
def bridge(T,F,protected):
    edits={}
    for _ in range(100):
        cc=comps(walk(T,F))
        indoor_cc=[c for c in cc if any(indoor(T[p]) for p in c)]
        if len(indoor_cc)<2:break
        labels={p:i for i,c in enumerate(indoor_cc) for p in c if indoor(T[p])}
        candidates=[]
        for p,i in labels.items():
            for dx,dy in ((1,0),(0,1)):
                line=[]
                for n in range(1,4):
                    q=(p[0]+n*dx,p[1]+n*dy)
                    if q in protected or q not in T:break
                    if q in labels:
                        if line and labels[q]!=i:
                            # Prefer a direct door near the middle of a seam;
                            # avoid corners and preserve a full approach tile.
                            candidates.append((len(line),abs((p[1] if dx else p[0])%24-12),p,q,line))
                        break
                    if not partition(T[q]) or 'door' in T[q]:break
                    line.append(q)
        if not candidates:break
        line=min(candidates)[-1]
        for j,q in enumerate(line):
            T[q]='t_door_metal_c' if j==0 else 't_thconc_floor';F.pop(q,None);edits[q]=T[q]
    return edits
def main():
    for mod in MODS:
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());changed=0
        for name,z,level in floor_groups(mod,es):
            if len(level)<2:continue
            count=max(len(es) for k,es in level.values())
            grids=[build_grid(level,i) for i in range(count)]
            baseT,baseF,fixed,vehicles=grids[0]
            protected=set.union(*(p|v for t,f,p,v in grids))
            # All independently weighted chunks must agree on any new seam.
            shared={q for q in baseT if all(partition(t[q]) or indoor(t[q]) for t,f,p,v in grids)}
            edits=bridge(baseT,baseF,protected|(set(baseT)-shared))
            if not edits:continue
            for (cx,cy),(k,opts) in level.items():
                subset={(x-cx*24,y-cy*24):t for (x,y),t in edits.items() if cx*24<=x<cx*24+24 and cy*24<=y<cy*24+24}
                if not subset:continue
                for e in opts:
                    o=e['object'];T,F=decode(o)
                    for p,t in subset.items():
                        T[p]=t;F.pop(p,None)
                    encode(T,F,24,24,o);changed+=1
        if changed:save(path,es);print(mod,changed)
if __name__=='__main__':main()
