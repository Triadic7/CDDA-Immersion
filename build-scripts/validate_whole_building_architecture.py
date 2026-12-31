#!/usr/bin/env python3
"""Offline preservation and static mapgen checks; not an engine test."""
import collections,json,subprocess
from whole_building_architecture import ROOT,MODS,DEFS,decode,transition,local_records,pass_t,pass_f,comps,floor_groups,build_grid,walk,save,encode,indoor
LOCAL_BASE='9d236753401f4c55fc174b4f5fe7f0b3361f915a'
REMOTE_BASE='0c7e8a079f528389165cd595a0d3bd9f1e2224e3'
BASE=LOCAL_BASE if subprocess.run(['git','cat-file','-e',LOCAL_BASE],cwd=ROOT,stderr=subprocess.DEVNULL).returncode==0 else REMOTE_BASE
def semantic(o):
    return {k:[{x:y for x,y in a.items() if x not in {'x','y'}} if isinstance(a,dict) else a for a in v] for k,v in o.items() if k.startswith('place_') and isinstance(v,list)}
def main():
    stats=collections.Counter();furniture=set();blocked=collections.Counter();stairs=collections.Counter();split=collections.Counter()
    for mod in MODS:
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());old=json.loads(subprocess.check_output(['git','show',BASE+':'+str(path.relative_to(ROOT))],cwd=ROOT))
        previous=collections.defaultdict(list)
        for e in old:previous[str(e.get('om_terrain'))].append(e)
        seen=collections.Counter()
        for e in es:
            k=str(e.get('om_terrain'));i=seen[k];seen[k]+=1
            before=previous[k][0 if mod=='vehicle_engineering_expanded' else i];o=e['object'];b=before['object']
            assert semantic(o)==semantic(b),(mod,k,'placement payload changed')
            if not o.get('rows') or k=='None':continue
            T,F=decode(o);BT,BF=decode(b)
            assert all(v in DEFS for v in list(T.values())+list(F.values())),(mod,k,'invalid terrain/furniture')
            assert {(p,t) for p,t in T.items() if transition(t)}=={(p,t) for p,t in BT.items() if transition(t)},(mod,k,'vertical transition changed')
            assert all(F.get(p)==f for p,f in BF.items() if f.startswith('f_ec_')),(mod,k,'unique fixture changed')
            furniture.update(F.values());stats['row_maps']+=1
            stats['changed_row_maps']+=T!=BT or F!=BF
            for typ,a in local_records(o):
                assert 0<=a['x']<24 and 0<=a['y']<24,(mod,k,typ,a)
                if typ=='place_monster':
                    stats['direct_encounter_records']+=1;p=(a['x'],a['y'])
                    if not pass_t(T[p]) or not pass_f(F.get(p)):blocked[(mod,str(a.get('group',a.get('monster'))))]+=1
        groups=floor_groups(mod,es)
        by_name=collections.defaultdict(dict)
        for name,z,level in groups:by_name[name][z]=level
        for name,levels in by_name.items():
            for z,level in levels.items():
                if z+1 not in levels:continue
                T=build_grid(level,0)[0];U=build_grid(levels[z+1],0)[0]
                for p,t in T.items():
                    if t=='t_stairs_up':
                        stats['upstairs_alignment_checks']+=1
                        assert U.get(p)=='t_stairs_down',(mod,name,z,p,'stairs mismatch')
        for name,z,level in groups:
            for i in range(max(len(e) for k,e in level.values())):
                T,F,_,_=build_grid(level,i)
                # Compare disconnected terrain islands and stair locations; not
                # every separate island is invalid (water, roof, fenced yard).
                c=comps(walk(T,F));sub=[a for a in c if any(indoor(T[p]) for p in a)]
                if len(sub)>1:split[mod]+=1
                stats['floor_options']+=1
                stairs[mod]+=sum(transition(t) for t in T.values())
    stats['custom_furniture_used']=sum(i.startswith('f_imm_') for i in furniture)
    report=dict(stats=stats,blocked_encounters={str(k):v for k,v in blocked.items()},multiple_indoor_components=split,vertical_transition_cells=stairs)
    print(json.dumps(report,indent=2));(ROOT/'build-scripts/whole_building_validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
