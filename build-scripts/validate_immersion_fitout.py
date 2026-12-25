#!/usr/bin/env python3
"""Static regression of actual serialized fitout maps versus pre-rollout revision.
Checks exact original payload multisets, fixed fixtures, stairs, map dimensions,
references, and direct encounter additions. Not an engine/world-generation test.
"""
import argparse,collections,json,subprocess
from pathlib import Path
from compile_immersion_fitout import ROOT,MODS,selected_groups
from immersion_furnishing import DEFS,pass_t,pass_f,transition,decode,connectivity
BASE='c11afa7f703f95edfd1f49e697e6a321e8cfcc4a'
REMOTE_BASE='0fb9e53927b89ca12fca58e36b977fb163e7ab60'
def payload(rs):
    return collections.Counter(json.dumps({k:v for k,v in a.items() if k not in ('x','y')},sort_keys=True) for a in rs if isinstance(a,dict))
def maps(entries):
    """Resolve weighted rows or the newly scoped nested wrappers by original OMT."""
    options=collections.defaultdict(list);nested={}
    for e in entries:
        if isinstance(e.get('nested_mapgen_id'),str):nested[e['nested_mapgen_id']]=e['object']
        if isinstance(e.get('om_terrain'),str):options[e['om_terrain']].append(e['object'])
    out={}
    for k,es in options.items():
        if len(es)==1:
            o=es[0];params=o.get('parameters',{})
            sel=next((v for n,v in params.items() if n.startswith('imm_arch_scope_') or n=='imm_blacksite_architecture'),None)
            if sel:
                switch=o['place_nested'][0]['chunks'][0]
                cs=[a[0] for a in sel['default']['distribution']]
                assert list(switch['cases'])==cs and switch['default']==switch['cases'][cs[0]]
                es=[nested[switch['cases'][c]] for c in cs]
        for i,o in enumerate(es):out[k,i]=o
    return out
def validate(mod,base):
    p=f'data/mods/{mod}/mapgen.json'
    old=json.loads(subprocess.check_output(['git','show',base+':'+p],cwd=ROOT));new=json.loads((ROOT/p).read_text(encoding='utf-8'));a=maps(old);b=maps(new)
    assert set(a)==set(b),(mod,set(a)-set(b),set(b)-set(a))
    stats=collections.Counter();used=set()
    for k,o in a.items():
        n=b[k];stats['maps']+=1
        for kind,rs in o.items():
            if kind.startswith('place_') and isinstance(rs,list):assert not (payload(rs)-payload(n.get(kind,[]))),(mod,k,kind,'lost payload')
        if not o.get('rows') or not n.get('rows'):continue
        t,f=decode(o);T,F=decode(n)
        assert len(T)==len(t) and len(n['rows'])==len(o['rows']),(mod,k,'shape')
        assert all(v in DEFS for v in (*T.values(),*F.values())),(mod,k,'unknown terrain or furniture')
        assert {(p,v) for p,v in t.items() if transition(v)}=={(p,v) for p,v in T.items() if transition(v)},(mod,k,'transition changed')
        assert all(F.get(p)==v for p,v in f.items() if v.startswith('f_ec_')),(mod,k,'special fixture changed')
        # Vehicle footprints are fully reserved by the compiler.
        if o.get('place_vehicles'):
            assert t==T,(mod,k,'vehicle-bearing terrain changed')
            if mod=='vehicle_engineering_expanded':
                from fitout_special_sites import swept
                protos={v['id']:v for v in json.loads((ROOT/'data/mods'/mod/'vehicles.json').read_text(encoding='utf-8')) if v.get('id') and v.get('parts')}
                assert all(F.get(p)==v for p,v in f.items()) and not (set(F)-set(f))&swept(o,protos),(mod,k,'vehicle clearance changed')
            else:assert f==F,(mod,k,'vehicle-bearing furniture changed')
        stats['changed_maps']+=t!=T or f!=F
        used.update(v for v in F.values() if v.startswith('f_imm_'))
        before=payload(o.get('place_monster',[]))
        for r in n.get('place_monster',[]):
            q=r.get('x'),r.get('y')
            if not all(isinstance(v,int) for v in q):continue
            assert q in T,(mod,k,q)
            stats['direct_encounters']+=1
            record=payload([r]);known=not(record-before)
            if known:before.subtract(record)
            if not pass_t(T[q]) or not pass_f(F.get(q)):
                stats['blocked_existing_encounters']+=1
                assert known,(mod,k,r,'new blocked encounter')
            if not known:stats['new_direct_encounters']+=1
    # Verify stitched same-index floors, including nested selections, and stairs.
    grouped=collections.defaultdict(dict)
    prior={(name,z):opts for name,z,opts,_ in selected_groups(mod,old)}
    for name,z,opts,_ in selected_groups(mod,new):
        for i,option in enumerate(opts):
            T={};F={}
            for (cx,cy),k,o in option:
                t,f=decode(o);T.update({(cx*24+x,cy*24+y):v for (x,y),v in t.items()});F.update({(cx*24+x,cy*24+y):v for (x,y),v in f.items()})
            grouped[name,i][z]=T
            stats['floor_options']+=1
            now=connectivity(T,F);stats['multiple_walkable_components']+=len(now)>1
            if (name,z) in prior:
                bt={};bf={};old_opts=prior[name,z]
                for (cx,cy),_,o in old_opts[i%len(old_opts)]:
                    t,f=decode(o);bt.update({(cx*24+x,cy*24+y):v for (x,y),v in t.items()});bf.update({(cx*24+x,cy*24+y):v for (x,y),v in f.items()})
                old_components=connectivity(bt,bf);stats['baseline_multiple_walkable_components']+=len(old_components)>1
                lookup={p:j for j,c in enumerate(now) for p in c}
                split=sum(len({lookup[p] for p in c if p in lookup})>1 for c in old_components)
                if split:raise AssertionError((mod,name,z,i,'preexisting walkable component split',split))
                stats['preserved_floor_connectivity']+=1
    for (name,i),levels in grouped.items():
        for z,T in levels.items():
            if z+1 not in levels:continue
            for p,t in T.items():
                if t=='t_stairs_up':
                    if levels[z+1].get(p)=='t_stairs_down':stats['aligned_stair_pairs']+=1
                    else:stats['existing_unmatched_stair_pairs']+=1
    return {'counts':dict(stats),'furniture_ids':sorted(used)}
def main():
    p=argparse.ArgumentParser();p.add_argument('--mods',nargs='+',choices=MODS,default=MODS);p.add_argument('--output',type=Path);p.add_argument('--base',default=BASE);a=p.parse_args()
    base=a.base
    if subprocess.run(['git','cat-file','-e',base],cwd=ROOT,stderr=subprocess.DEVNULL).returncode:base=REMOTE_BASE
    report={}
    for m in a.mods:
        report[m]=validate(m,base);print(m,report[m]['counts'],flush=True)
    if a.output:a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
