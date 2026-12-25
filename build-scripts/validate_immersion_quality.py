"""Baseline-relative data checks and honest room-quality metrics (not runtime)."""
import argparse,json
from collections import Counter
from pathlib import Path
from immersion_quality import *
from validate_immersion_density import previous
from render_immersion_fitout import art

def validate(base):
    total=Counter();report={}
    for mod in MODS:
        old=previous(mod,base);new=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text())
        assert len(old)==len(new),mod
        stats=Counter();variants=[]
        for a,b in zip(old,new):
            assert {k:v for k,v in a.items() if k!='object'}=={k:v for k,v in b.items() if k!='object'}
            if a==b:continue
            x,y=a['object'],b['object'];T,F=decode(x);U,G=decode(y)
            assert len(y['rows'])==24 and all(len(r)==24 for r in y['rows'])
            assert T.keys()==U.keys()
            for key in x.keys()|y.keys():
                if key in ('terrain','furniture','rows'):continue
                if key=='place_item':
                    assert y.get(key,[])[:len(x.get(key,[]))]==x.get(key,[])
                else:assert x.get(key)==y.get(key),(mod,key)
            assert all(v in DEFS and art.resolve(v)!='unknown' for p,v in U.items() if T[p]!=v),(mod,'terrain sprite')
            assert all(v in DEFS and art.resolve(v)!='unknown' for p,v in G.items() if F.get(p)!=v),(mod,'furniture sprite')
            assert all(U[p]==t for p,t in T.items() if transition(t) or 'door' in t or t.startswith('t_imm_light')),(mod,'transition/light/door')
            _,_,fixed,protected,vehicles=grid_load({(0,0):x})
            assert all(G.get(p)==F.get(p) for p in fixed),(mod,'fixed furniture')
            assert all(G.get(p)==F.get(p) for p,f in F.items() if categories(f) or short(f) in FLOOR_CAPS),(mod,'rare decor')
            if x.get('place_vehicles'):assert T==U and F==G,(mod,'vehicle')
            for r in y.get('place_item',[])[len(x.get('place_item',[])):]:
                p=(r['x'],r['y']);assert p in G and pass_t(U[p]),(mod,'clutter')
            stats['changed_chunks']+=1;stats['new_furniture']+=len(G)-len(F)
            stats['terrain_tiles_changed']+=sum(T[p]!=U[p] for p in T)
            stats['clutter']+=len(y.get('place_item',[]))-len(x.get('place_item',[]))
        for (n,z,bopts,_),(nn,zz,aopts,_) in zip(selected_groups(mod,old),selected_groups(mod,new)):
            assert (n,z,len(bopts))==(nn,zz,len(aopts))
            for i,(b,a) in enumerate(zip(bopts,aopts)):
                if not b:continue
                T,F,*_=grid_load({p:o for p,k,o in b});U,G,*_=grid_load({p:o for p,k,o in a})
                assert T.keys()==U.keys() and path_ok(U,G,connectivity(T,F)),(mod,n,z,i,'path')
                bf=Counter(F.values());af=Counter(G.values())
                assert all(af[f]==bf[f] for f in af if categories(f) or short(f) in FLOOR_CAPS),(mod,n,z,i,'rare budget')
                stats['floor_options']+=1
                for label,V,H in [('before',T,F),('after',U,G)]:
                    d,w=flags(V);stats[label+'_door_flags']+=len(d);stats[label+'_isolated_walls']+=len(w)
                    roles,_=explicit_roles(mod,n,z,i);profile=profile_for(mod,n,z)
                    for r in room_cells(V):
                        role=fixture_role(r,H,roles,profile)
                        if role=='bedroom' and len(r)>=16:
                            stats[label+'_bedrooms']+=1;stats[label+'_bedless']+=not any(H.get(p) in BEDS for p in r)
                        if role not in ('skip',None) and len(r)>=12:
                            stats[label+'_room_area']+=len(r);stats[label+'_furnished_tiles']+=sum(p in H for p in r)
        report[mod]=dict(stats);total.update(stats);print(mod,dict(stats),flush=True)
    return {'total':dict(total),'mods':report,'limitations':'Offline static data, fixed variant selector. Jamb/isolated-wall checks are heuristic; bedroom classification excludes closets and may miss untagged residential space. No in-engine or visual quality score.'}
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--base',required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args();a.report.write_text(json.dumps(validate(a.base),indent=2)+'\n')
