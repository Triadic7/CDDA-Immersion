#!/usr/bin/env python3
"""Static atlas contact sheets for every floor option (no engine rendering)."""
import argparse,collections,functools,json,random
from pathlib import Path
from PIL import Image,ImageDraw
import render_immersion_architecture as art
from whole_building_architecture import ROOT,MODS,floor_groups,build_grid,decode
for mod in ['last_evacuation','vehicle_engineering_expanded','zombie_diversity_expanded']:
    art.load_config(ROOT/'data/mods'/mod/'mod_tileset.json')
for p in list((ROOT/'data/json/monsters').rglob('*.json'))+[p for m in MODS for p in (ROOT/'data/mods'/m).glob('*.json')]:
    try: data=json.loads(p.read_text())
    except ValueError:continue
    if not isinstance(data,list):continue
    for d in data:
        if isinstance(d,dict) and d.get('type') in {'terrain','furniture','MONSTER','monstergroup'} and isinstance(i:=d.get('id',d.get('name')),str):art.defs[i]=d
@functools.lru_cache(None)
def sprite(g,n,rot):
    p,ox,oy=art.crop(g,n)
    if rot:p=p.rotate(rot*90)
    return p.resize((max(1,p.width//4),max(1,p.height//4)),Image.Resampling.NEAREST),ox//4,oy//4
def draw(im,i,x,y,rng,grid=None):
    if i in (None,'t_null','f_null'):return
    g,d=art.tiles[art.resolve(i)];sub,rot=art.connection(grid,x,y,i) if grid else (None,0)
    if d.get('multitile') and sub:
        sd=next((a for a in d.get('additional_tiles',[]) if a['id']==sub),None)
        if sd:d=d|sd
    for k in ('bg','fg'):
        if k not in d:continue
        n,single=art.pick(d[k],rot,rng)
        if n is None:continue
        p,ox,oy=sprite(g,n,rot if single and d.get('rotates',d.get('multitile',False)) else 0)
        im.alpha_composite(p,(x*8+ox,y*8+oy))
def render(level,i):
    T,F,_,_=build_grid(level,i);x0=min(x for x,y in T);y0=min(y for x,y in T);w=max(x for x,y in T)-x0+1;h=max(y for x,y in T)-y0+1
    ts=[[T.get((x+x0,y+y0),'t_null') for x in range(w)] for y in range(h)]
    fs=[[F.get((x+x0,y+y0),'f_null') for x in range(w)] for y in range(h)]
    im=Image.new('RGBA',(w*8,h*8),(38,38,38,255));rng=random.Random(12345)
    for y,row in enumerate(ts):
        for x,t in enumerate(row):draw(im,t,x,y,rng,ts)
    for y,row in enumerate(fs):
        for x,f in enumerate(row):draw(im,f,x,y,rng,fs)
    # Direct monsters only; group rolls, runtime density, NPCs, vehicles, signs,
    # field rendering, lighting, item symbols and fog are not simulated.
    for (cx,cy),(k,es) in sorted(level.items()):
        o=es[i%len(es)]['object']
        for a in o.get('place_monster',[]):
            if not isinstance(a.get('monster'),str) or rng.randrange(100)>=a.get('chance',100):continue
            x=a.get('x');y=a.get('y')
            if isinstance(x,int) and isinstance(y,int):draw(im,a['monster'],cx*24+x-x0,cy*24+y-y0,rng)
    return im.convert('RGB')
def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);args=p.parse_args();out=args.output;out.mkdir(parents=True,exist_ok=True)
    index=[];n=0
    for mod in MODS:
        es=json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text()); imgs=[]
        for name,z,level in floor_groups(mod,es):
            for i in range(max(len(e) for k,e in level.values())):
                im=render(level,i);file=f'{mod}__{name}__z{z}__option{i+1}.png';im.save(out/file,compress_level=2)
                index.append(file);im.thumbnail((290,210),Image.Resampling.NEAREST);imgs.append((name,z,i,im));n+=1
        for j in range(0,len(imgs),24):
            part=imgs[j:j+24];sheet=Image.new('RGB',(1200,240*((len(part)+3)//4)),(26,26,26));d=ImageDraw.Draw(sheet)
            for k,(name,z,i,im) in enumerate(part):
                x=k%4*300;y=k//4*240;sheet.paste(im,(x+(300-im.width)//2,y));d.text((x+4,y+212),name[:43],fill='white');d.text((x+4,y+225),f'z{z} option {i+1}',fill='white')
            sheet.save(out/f'contact_{mod}_{j//24+1:02}.png')
        print(mod,len(imgs),flush=True)
    (out/'index.json').write_text(json.dumps({'files':index,'missing_sprite_ids':art.missing,'looks_like_fallbacks':{str(k):v for k,v in art.fallback.items()}},indent=2))
    print('total',n,'missing sprite IDs',art.missing,flush=True)
if __name__=='__main__':main()
