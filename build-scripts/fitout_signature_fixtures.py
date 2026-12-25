"""Place seven previously unused catalogue fixtures in reviewed, appropriate
contexts. These are semantic style/functional choices, not condition swaps."""
import collections,json
from compile_immersion_fitout import ROOT,selected_groups
from immersion_furnishing import indoor,pass_t,pass_f,neighbors,connectivity,transition
from fitout_special_sites import reserved
from refine_immersion_architecture import decode
from apply_immersion_architecture import encode
from benchmark_architecture import save
PLANS={
'vertical_cataclysm':[
 ('ec_vc_hotel_v2','glass_shower_cubicle','freestanding_bathtub',False),
 ('ec_vc_medical_v1','adjustable_hospital_bed','dialysis_station',True),
 ('ec_vc_medical_v2','examination_couch','radiography_equipment',True),
 ('ec_vc_parking_v2','modular_sandbag_barrier','reinforced_sandbag_barrier',False),
 ('ec_vc_garden_v3','bronze_sculpture','stone_sculpture',False)],
'megastructures':[
 ('ec_ms_shopping_v3','glass_retail_display','jewelry_display_cabinet',True),
 ('ec_ms_park_v3','retro_arcade_cabinet','pinball_machine',True)]
}
def run(mod,plans):
    p=ROOT/'data/mods'/mod/'mapgen.json';es=json.loads(p.read_text(encoding='utf-8'));groups=list(selected_groups(mod,es))
    done=[]
    for name,anchor,fixture,add in plans:
        target='f_imm_'+fixture;source='f_imm_'+anchor;success=False
        for n,z,opts,_ in groups:
            if n!=name or success:continue
            for opt in opts:
                for _,key,o in opt:
                    if o.get('place_vehicles'):continue
                    t,f=decode(o);block=reserved(o);before=f.copy()
                    for q,v in sorted(f.items()):
                        if v!=source:continue
                        points=neighbors(q) if add else [q]
                        for a in points:
                            if a not in t or a in block or (add and a in f) or transition(t[a]) or 'door' in t[a] or not pass_t(t[a]):continue
                            if add and not indoor(t[a]):continue
                            if any('door' in t.get(b,'') or transition(t.get(b,'')) for b in neighbors(a)):continue
                            f[a]=target
                            if len(connectivity(t,f))<=len(connectivity(t,before)):
                                encode(t,f,24,24,o);done.append((name,z,key,target,a));success=True;break
                            f=before.copy()
                        if success:break
                    if success:break
                if success:break
        if not success:print('No safe appropriate slot',name,fixture,flush=True)
    if done:save(p,es)
    for d in done:print(d,flush=True)
if __name__=='__main__':
    for m,plans in PLANS.items():run(m,plans)
