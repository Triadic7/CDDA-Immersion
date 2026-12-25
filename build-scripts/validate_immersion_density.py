"""Baseline-relative audit for additive placements, real IDs and clearance."""
import argparse,collections,json,subprocess
from pathlib import Path
from immersion_vehicle_activity import MODELS,PROTOTYPES,swept,existing_showcase_clearance,allowed_surface
from immersion_density import CLUTTER,grid_load,connectivity,pass_t,pass_f,categories,DEFS,transition,decode,neighbors
from compile_immersion_fitout import ROOT,MODS,selected_groups,path_ok
def previous(mod,base):
    return json.loads(subprocess.check_output(['git','show',f'{base}:data/mods/{mod}/mapgen.json'],cwd=ROOT))
def key(x):return json.dumps(x,sort_keys=True)
def validate(base):
    itemids=set()
    for p in (ROOT/'data/json/items').rglob('*.json'):
        for e in json.loads(p.read_text()):
            if isinstance(e,dict) and isinstance(e.get('id'),str):itemids.add(e['id'])
    counts=collections.Counter();mods={};sprites=set()
    for mod in MODS:
        old=previous(mod,base);new=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text());assert len(old)==len(new),mod
        c=collections.Counter()
        for a,b in zip(old,new):
            if a==b:continue
            assert {k:v for k,v in a.items() if k!='object'}=={k:v for k,v in b.items() if k!='object'},mod
            oa,ob=a['object'],b['object'];T,F=decode(oa);U,G=decode(ob)
            assert T==U,(mod,'geometry')
            assert all(G.get(p)==f for p,f in F.items()),(mod,'original furniture')
            assert all(f in DEFS and not categories(f) for p,f in G.items() if p not in F),(mod,'new furniture ID/rarity')
            for k in set(oa)|set(ob):
                if k in ('rows','terrain','furniture','place_item','place_vehicles'):continue
                assert oa.get(k)==ob.get(k),(mod,k)
            _,_,_,protected,_=grid_load({(0,0):oa})
            if mod=='vehicle_engineering_expanded':
                _,_,_,protected,_=grid_load({(0,0):{k:v for k,v in oa.items() if k not in ('place_vehicles','furniture')}})
                protected|=existing_showcase_clearance(oa)
            assert not (set(G)-set(F))&protected,(mod,'protected placement')
            sprites.update(f for p,f in G.items() if p not in F)
            c['furniture']+=len(G)-len(F);c['chunks']+=1
            for k in ('place_item','place_vehicles'):
                before=oa.get(k,[]);after=ob.get(k,[])
                assert after[:len(before)]==before,(mod,k,'modified original record')
                for record in after[len(before):]:
                    pos=record['x'],record['y'];assert pos in T and pos not in protected,(mod,k,pos)
                    if k=='place_item':
                        assert record['item'] in itemids and record['chance']==30 and pos in G,(mod,record)
                        c['clutter']+=1
                    else:
                        model=record['vehicle'];_,chance=MODELS[model];allowed=allowed_surface(model,str(a.get('om_terrain',a.get('nested_mapgen_id',''))))
                        area=swept(pos,model)
                        assert all(T.get(p) in allowed and p not in G and p not in protected for p in area),(mod,'vehicle clearance',record)
                        assert record['chance']==chance and record['fuel']==-1 and record['status']==1
                        # Worst-case local vehicle blocking: every cardinal hull orientation.
                        for rot in range(4):
                            footprint=set()
                            for dx,dy in PROTOTYPES[model]:
                                for _ in range(rot):dx,dy=-dy,dx
                                footprint.add((pos[0]+dx,pos[1]+dy))
                            H=G|{q:'f_wall' for q in footprint}
                            assert path_ok(T,H,connectivity(T,G)),(mod,'vehicle blocks local path',record)
                        c['vehicles']+=1
        oldgroups=list(selected_groups(mod,old));newgroups=list(selected_groups(mod,new));assert len(oldgroups)==len(newgroups)
        for (n,z,os,_),(nn,zz,ns,_) in zip(oldgroups,newgroups):
            assert (n,z,len(os))==(nn,zz,len(ns))
            for bo,ao in zip(os,ns):
                if not bo:continue
                T,F,*_=grid_load({p:o for p,k,o in bo});U,G,*_=grid_load({p:o for p,k,o in ao})
                assert T==U and path_ok(T,G,connectivity(T,F)),(mod,n,z,'walkability')
                c['floor_options']+=1
                c['original_walkable']+=sum(map(len,connectivity(T,F)));c['final_walkable']+=sum(map(len,connectivity(T,G)))
        mods[mod]=dict(c);counts.update(c);print(mod,dict(c),flush=True)
    from render_immersion_fitout import art
    assert all(art.resolve(f)!='unknown' for f in sprites), 'missing furniture sprites'
    return {'total':dict(counts),'mods':mods,'added_furniture_sprite_ids':len(sprites),'missing_added_furniture_sprites':[]}
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--base',required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    a.report.write_text(json.dumps(validate(a.base),indent=2)+'\n')
