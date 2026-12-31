"""Offline baseline-relative regression: immutable payloads, room access, sprites."""
import argparse,json,collections
from pathlib import Path
from validate_immersion_density import previous
from compile_immersion_fitout import ROOT,MODS,selected_groups,path_ok
from immersion_furnishing import *
from immersion_complete_rooms import room_cells,FIXTURES
from immersion_population import RESIDENT,CIVIL,RESEARCH,EXPERIMENT,BUGS,REWARDS,LOCKED
from immersion_vehicle_activity import existing_showcase_clearance
from render_immersion_fitout import art
from apply_immersion_architecture import prop
READERS={'t_card_military','t_card_science','t_card_industrial'}
NEW_ITEMS={item:(chance,amount) for records in REWARDS.values() for item,chance,amount in records}|{'id_military':(45,1)}
def validate(base):
    total=collections.Counter();reports={};sprites=set();monsters=set();errors=[]
    for mod in MODS:
        old=previous(mod,base);new=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text());assert len(old)==len(new)
        c=collections.Counter()
        for a,b in zip(old,new):
            if a==b:continue
            assert {k:v for k,v in a.items() if k!='object'}=={k:v for k,v in b.items() if k!='object'}
            oa,ob=a['object'],b['object'];T,F=decode(oa);U,G=decode(ob)
            c['chunks']+=1;c['terrain_changed']+=sum(T[p]!=U[p] for p in T);c['furniture_delta']+=len(G)-len(F)
            _,_,fixed,protected,vehicles=grid_load({(0,0):oa})
            if any(transition(T[p]) for p in T if U[p]!=T[p]):raise AssertionError((mod,'stairs'))
            assert all(U[p]==T[p] for p in protected if p in T),(mod,'protected terrain')
            assert all(G.get(p)==F.get(p) for p in fixed if p in F),(mod,'fixed furniture')
            assert all(G.get(p)==f for p,f in F.items() if categories(f) or short(f) in FLOOR_CAPS),(mod,'rare fixture moved')
            assert all(v in DEFS for v in U.values()) and all(v in DEFS for v in G.values()),mod
            for p,v in G.items():
                if F.get(p)!=v:
                    sprites.add(v);assert art.resolve(v)!='unknown',(mod,'missing furniture sprite',v)
            for p,v in U.items():
                if T[p]!=v:assert art.resolve(v)!='unknown',(mod,'missing terrain sprite',v)
            if oa.get('place_vehicles'):
                assert T==U and oa['place_vehicles']==ob['place_vehicles'],(mod,'vehicle terrain/record')
                if mod=='vehicle_engineering_expanded':assert all(G.get(p)==F.get(p) for p in existing_showcase_clearance(oa)),(mod,'vehicle clearance')
                else:assert F==G,(mod,'vehicle chunk')
            for k in oa.keys()|ob.keys():
                if k in ('rows','terrain','furniture','place_item','place_monster','place_graffiti'):continue
                assert oa.get(k)==ob.get(k),(mod,k,'changed gameplay payload')
            for k in ('place_item','place_monster','place_graffiti'):
                before=oa.get(k,[]);after=ob.get(k,[]);assert after[:len(before)]==before,(mod,k,'original record changed')
                for r in after[len(before):]:
                    p=r['x'],r['y'];assert p in T,(mod,k,'out of bounds')
                    if k=='place_monster':
                        assert p not in protected and p not in G and pass_t(U[p]) and not transition(U[p]),(mod,'spawn blocked',r)
                        assert r['monster'] in RESIDENT+CIVIL+RESEARCH+EXPERIMENT+BUGS and r['monster'] in art.tiles,(mod,'monster sprite',r)
                        assert r['chance'] in (65,80) and r['one_or_none'] is True
                        monsters.add(r['monster']);c['encounters']+=1
                        if r['monster'] in EXPERIMENT:c['experimental']+=1
                    elif k=='place_item':
                        assert p not in protected and pass_t(U[p]),(mod,'new loot blocked',r)
                        assert r['item'] in NEW_ITEMS and (r['chance'],r['amount'])==NEW_ITEMS[r['item']],(mod,'loot budget',r)
                        c['loot_candidates']+=1
                    else:c['service_signs']+=1
            for p,v in U.items():
                if T[p]!=v and v in LOCKED:c['locks']+=1
                if T[p]!=v and v in READERS:c['readers']+=1
        for (n,z,bo,_),(nn,zz,ao,_) in zip(selected_groups(mod,old),selected_groups(mod,new)):
            assert (n,z,len(bo))==(nn,zz,len(ao))
            for bopt,aopt in zip(bo,ao):
                if not bopt:continue
                T,F,*_=grid_load({p:o for p,k,o in bopt});U,G,*_=grid_load({p:o for p,k,o in aopt})
                assert T.keys()==U.keys() and path_ok(U,G,connectivity(T,F)),(mod,n,z,'potential connectivity split')
                # No rare furniture count growth. Ordinary moved fixtures remain.
                bf=collections.Counter(F.values());af=collections.Counter(G.values())
                assert all(af[f]>=count for f,count in bf.items()),(mod,n,z,'lost furniture')
                assert all(af[f]==bf[f] for f in af if categories(f) or short(f) in FLOOR_CAPS),(mod,n,z,'rare furniture budget')
                # New locks must only lead to small optional side rooms, never a
                # stair, exterior access or other mandatory corridor.
                newlocks={p for p,v in U.items() if v in LOCKED and T[p]!=v}
                rooms=room_cells(U)
                for p in newlocks:
                    sides=[r for r in rooms if any(q in r for q in neighbors(p))]
                    small=[r for r in sides if len(r)<=40 and not any(transition(U[q]) for q in r)]
                    assert small,(mod,n,z,'lock lacks optional room',p)
                    if U[p]=='t_door_metal_locked':
                        readers=[q for q in neighbors(p) if U.get(q) in READERS]
                        assert readers,(mod,n,z,'missing adjacent reader',p)
                        assert any(any(pass_t(U.get(v)) and v not in small[0] and pass_f(G.get(v)) for v in neighbors(q)) for q in readers),(mod,n,z,'reader inaccessible',p)
                    assert prop(U[p],'bash') or prop(U[p],'oxytorch') or prop(U[p],'lockpick_result'),(mod,n,z,'no alternate access')
                c['floor_options']+=1;c['walkable_before']+=sum(map(len,connectivity(T,F)));c['walkable_after']+=sum(map(len,connectivity(U,G)))
        reports[mod]=dict(c);total.update(c);print(mod,dict(c),flush=True)
    return {'total':dict(total),'mods':reports,'monster_sprite_ids':sorted(monsters),'changed_furniture_sprite_ids':len(sprites)}
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--base',required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args();a.report.write_text(json.dumps(validate(a.base),indent=2)+'\n')
