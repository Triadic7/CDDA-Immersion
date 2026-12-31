"""Apply additive activity and parking pass, recording each floor option."""
import argparse,json,collections
from pathlib import Path
from immersion_density import compile_option
from compile_immersion_fitout import ROOT,MODS,selected_groups
from benchmark_architecture import save
def main():
    p=argparse.ArgumentParser();p.add_argument('--report',type=Path,required=True);p.add_argument('--mods',nargs='+',choices=MODS,default=MODS);a=p.parse_args();report={}
    for mod in a.mods:
        path=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(path.read_text());seen=set();rows=[]
        for name,z,opts,_ in selected_groups(mod,es):
            for i,opt in enumerate(opts):
                if opt:rows.append({'name':name,'z':z,'variant':i,**compile_option(mod,name,z,i,opt,seen)})
        save(path,es);report[mod]=rows;a.report.write_text(json.dumps(report,indent=2)+'\n')
        print(mod,len(rows),'furniture +',sum(r.get('after',0)-r.get('before',0) for r in rows),'clutter',sum(r.get('clutter',0) for r in rows),'vehicles',sum(r.get('vehicles',0) for r in rows),'skipped',collections.Counter(r.get('skip') for r in rows if 'skip'in r),flush=True)
if __name__=='__main__':main()
