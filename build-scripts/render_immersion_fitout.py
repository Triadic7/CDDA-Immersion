#!/usr/bin/env python3
"""Render actual compiled floor options with real UltiCa sprites at 8px or 32px.
Fixed seed, terrain/furniture autotiling and sampled direct monsters. Not an
engine render: no lighting, vehicles, groups, items, NPC AI, fog or field density.
"""
import argparse,collections,json,random
from pathlib import Path
from PIL import Image,ImageDraw
from compile_immersion_fitout import ROOT,MODS,selected_groups
from refine_immersion_architecture import decode
from render_whole_building_variants import draw as draw_small,art
for mod in MODS:
    p=ROOT/'data/mods'/mod/'mod_tileset.json'
    if p.exists() and mod not in ('aquatic_expansion','vertical_cataclysm','megastructures','lost_prototypes','last_evacuation','vehicle_engineering_expanded'):
        try:art.load_config(p)
        except (KeyError,ValueError,FileNotFoundError) as exc:print('tileset not loaded',mod,str(exc))
def render(option,scale,seed=12345):
    T={};F={};m=[];rng=random.Random(seed)
    for (cx,cy),_,o in option:
        t,f=decode(o)
        T.update({(cx*24+x,cy*24+y):v for (x,y),v in t.items()});F.update({(cx*24+x,cy*24+y):v for (x,y),v in f.items()})
        for a in o.get('place_monster',[]):
            if isinstance(a.get('monster'),str) and rng.randrange(100)<a.get('chance',100):
                if isinstance(a.get('x'),int) and isinstance(a.get('y'),int):m.append((cx*24+a['x'],cy*24+a['y'],a['monster']))
    x0=min(x for x,y in T);y0=min(y for x,y in T);w=max(x for x,y in T)-x0+1;h=max(y for x,y in T)-y0+1
    grids=[[ [D.get((x+x0,y+y0),null) for x in range(w)] for y in range(h)] for D,null in ((T,'t_null'),(F,'f_null'))]
    im=Image.new('RGBA',(w*scale,h*scale),(35,35,35,255));draw=draw_small if scale==8 else art.draw;rng=random.Random(seed)
    for grid in grids:
        for y,row in enumerate(grid):
            for x,f in enumerate(row):draw(im,f,x,y,rng,grid)
    for x,y,f in m:draw(im,f,x-x0,y-y0,rng)
    return im.convert('RGB')
def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--mods',nargs='+',choices=MODS,default=MODS);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    files=[];benchmarks={('vertical_cataclysm','ec_vc_residential_v2',4,0):'Luxury-Tower-Floor4',('lost_prototypes','ec_lp_blacksite',-1,0):'Blacksite-B1',('megastructures','ec_ms_auto_v1',0,0):'Automobile-Plant',('aquatic_expansion','ec_aq_shipyard',0,0):'Industrial-Shipyard',('lost_prototypes','ec_lp_shelter',-1,0):'Executive-Shelter-B1'}
    for mod in a.mods:
        es=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text(encoding='utf-8'));thumbs=[]
        for name,z,options,_ in selected_groups(mod,es):
            for i,opt in enumerate(options):
                if not opt:continue
                im=render(opt,8);namefile=f'{mod}__{name}__z{z}__option{i+1}.png';im.save(a.output/namefile,compress_level=3);files.append(namefile)
                if (mod,name,z,i) in benchmarks:
                    render(opt,32).save(a.output/(benchmarks[mod,name,z,i]+'-Actual.png'),compress_level=4)
                im.thumbnail((290,190),Image.Resampling.NEAREST);thumbs.append((name,z,i,im))
        for start in range(0,len(thumbs),24):
            sub=thumbs[start:start+24];sheet=Image.new('RGB',(1200,220*((len(sub)+3)//4)),(30,30,30));d=ImageDraw.Draw(sheet)
            for j,(name,z,i,im) in enumerate(sub):
                x=j%4*300;y=j//4*220;sheet.paste(im,(x+(300-im.width)//2,y));d.text((x+3,y+192),name[:43],fill='white');d.text((x+3,y+205),f'z{z} option {i+1}',fill='white')
            sheet.save(a.output/f'contact_{mod}_{start//24+1:02}.png')
        print(mod,len(thumbs),flush=True)
    (a.output/'render-index.json').write_text(json.dumps({'files':files,'missing_sprite_ids':dict(art.missing),'looks_like_fallbacks':{str(k):v for k,v in art.fallback.items()},'limitations':'No engine lighting, vehicles, groups, items, NPCs, fields or fog; static deterministic direct monster rolls.'},indent=2),encoding='utf-8')
    print('rendered',len(files),'floor options; unresolved sprite IDs',dict(art.missing),flush=True)
if __name__=='__main__':main()
