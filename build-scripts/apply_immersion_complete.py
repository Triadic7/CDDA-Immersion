"""Apply stages independently, or run priority benchmarks in memory."""
import argparse,json,collections,copy
from pathlib import Path
from compile_immersion_fitout import ROOT,MODS,selected_groups
from benchmark_architecture import save
from immersion_complete_rooms import architecture
STAGES=('residential','residential_bath','security','population','loot','support')
BENCH={'vertical_cataclysm':('ec_vc_residential_v2',4),'lost_prototypes':('ec_lp_blacksite',-1),'megastructures':('ec_ms_airport_v2',0),'aquatic_expansion':('ec_aq_shipyard',0)}
def valid(objs):
    return all(len(o.get('rows',[]))==24 and all(len(r)==24 for r in o['rows']) and not o.keys()&{'palettes','mapping','place_nested','rotation'} for o in objs.values())
def run(es,mod,stage,bench=False):
    seen=set();stats=collections.Counter()
    for name,z,opts,_ in selected_groups(mod,es):
        if bench and (name,z)!=BENCH.get(mod):continue
        for i,opt in enumerate(opts):
            if not opt or (bench and i):continue
            objs={p:o for p,k,o in opt}
            if not valid(objs):stats['unsupported']+=1;continue
            if stage in ('residential','residential_bath','security','support'):d,_=architecture(mod,name,z,i,objs,stage,seen)
            elif stage=="population":
                from immersion_population import populate
                d=populate(mod,name,z,i,objs,seen)
            else:
                from immersion_population import loot
                d=loot(mod,name,z,i,objs,seen)
            stats.update(d);seen.update(map(id,objs.values()))
    return dict(stats)
def main():
    p=argparse.ArgumentParser();p.add_argument('--stage',choices=STAGES);p.add_argument('--mods',nargs='+',choices=MODS,default=MODS);p.add_argument('--benchmark',type=Path);p.add_argument('--report',type=Path,required=True);a=p.parse_args();report={}
    for mod in a.mods:
        if a.benchmark and mod not in BENCH:continue
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());old=copy.deepcopy(es)
        if a.benchmark:
            report[mod]={s:run(es,mod,s,True) for s in STAGES}
            from render_immersion_density import render
            name,z=BENCH[mod]
            a.benchmark.mkdir(parents=True,exist_ok=True)
            for phase,entries in [('before',old),('after',es)]:
                opt=next(opts[0] for n,l,opts,_ in selected_groups(mod,entries) if (n,l)==(name,z));render(opt,8 if mod in ('megastructures','aquatic_expansion') else 32).save(a.benchmark/f'{mod}-{phase}.png')
        else:
            report[mod]=run(es,mod,a.stage)
            if es!=old:save(path,es)
        print(mod,report[mod],flush=True);a.report.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
