"""Real-atlas, same-seed comparison of security, architecture and encounter changes."""
import argparse,json
from pathlib import Path
from PIL import Image,ImageDraw
from compile_immersion_fitout import ROOT,MODS,selected_groups
from immersion_furnishing import grid_load
from validate_immersion_density import previous
from render_immersion_density import render
from render_immersion_fitout import art
BENCH={('vertical_cataclysm','ec_vc_residential_v2',4):'Luxury-Tower-Floor4',('lost_prototypes','ec_lp_blacksite',-1):'Blacksite-B1',('megastructures','ec_ms_airport_v2',0):'International-Airport',('aquatic_expansion','ec_aq_shipyard',0):'Industrial-Shipyard',('megastructures','ec_ms_auto_v1',0):'Automobile-Plant'}
def score(b,c):
    T,F,*_=grid_load({p:o for p,k,o in b});U,G,*_=grid_load({p:o for p,k,o in c})
    old=sum(len(o.get('place_monster',[])) for _,_,o in b);new=sum(len(o.get('place_monster',[])) for _,_,o in c)
    return sum(T[p]!=U[p] for p in T),new-old,len(G)-len(F),len(T)
def main():
    p=argparse.ArgumentParser();p.add_argument('--base',required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    index=[]
    for mod in MODS:
        old=previous(mod,a.base);new=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text());rows=[]
        for (name,z,bs,_),(_,_,cs,_) in zip(selected_groups(mod,old),selected_groups(mod,new)):
            for i,(b,c) in enumerate(zip(bs,cs)):
                if b:rows.append((score(b,c),name,z,i,b,c))
        if not rows:continue
        wanted=[max(rows,key=lambda q:q[0][0]+q[0][1]+q[0][2])]
        wanted.extend(r for r in rows if (mod,r[1],r[2]) in BENCH and r[3]==0 and r not in wanted)
        for (terrain,monsters,furniture,size),name,z,i,b,c in wanted:
            label=BENCH.get((mod,name,z),mod+'-'+name+'-z'+str(z)+'-v'+str(i+1))
            scale=32 if size<=3000 else 8
            before=render(b,scale);after=render(c,scale)
            im=Image.new('RGB',(before.width+after.width+12,max(before.height,after.height)+40),(27,27,27));d=ImageDraw.Draw(im);d.text((6,6),'BEFORE',fill='white');d.text((before.width+18,6),f'AFTER: {terrain} terrain changes | +{monsters} encounter candidates | +{furniture} furniture',fill='white')
            im.paste(before,(0,40));im.paste(after,(before.width+12,40));im.save(a.output/(label+'.png'),compress_level=4)
            index.append({'file':label+'.png','mod':mod,'special':name,'z':z,'variant':i,'changed_terrain':terrain,'added_encounter_candidates':monsters,'additional_furniture':furniture,'tile_pixels':scale})
        print(mod,len(wanted),flush=True)
    (a.output/'index.json').write_text(json.dumps({'previews':index,'unresolved_sprite_ids':dict(art.missing),'limitations':'Fixed seed atlas sampler, not engine; direct monster and item rolls only; approximate vehicle parts, no damage/lighting/fog/NPC/group/evolution runtime simulation.'},indent=2))
if __name__=='__main__':main()
