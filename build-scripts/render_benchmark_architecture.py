#!/usr/bin/env python3
"""Render exact generated JSON slices, including the shared Blacksite selector.

No invented sprites, furniture, layout, simulated RGB lighting or runtime
visibility. Draws directly from the UltiCa and mod atlases.
"""
import argparse, json, random
from pathlib import Path
from PIL import Image, ImageDraw
import render_immersion_architecture as art
from benchmark_architecture import TOWER,LAB,floor_data

def raster(level,seed=12345,scale=32):
    w=(max(x for x,y in level)+1)*24;h=(max(y for x,y in level)+1)*24
    T=[['t_null']*w for _ in range(h)];F=[['f_null']*w for _ in range(h)]
    mobs=[];fields=[];graffiti=[];r=random.Random(seed)
    for (cx,cy),o in sorted(level.items()):
        for y,row in enumerate(o['rows']):
            for x,c in enumerate(row):
                T[cy*24+y][cx*24+x]=o['terrain'][c];F[cy*24+y][cx*24+x]=o.get('furniture',{}).get(c,'f_null')
        for k in ['place_monster','place_fields','place_graffiti','place_toilets']:
            for a in o.get(k,[]):
                if r.randrange(100)>=a.get('chance',100):continue
                x=cx*24+a['x'];y=cy*24+a['y']
                if k=='place_monster' and a.get('monster'):mobs.append((x,y,a['monster']))
                elif k=='place_fields':fields.append((x,y,a['field']))
                elif k=='place_graffiti':graffiti.append((x,y))
                elif k=='place_toilets':F[y][x]='f_toilet'
    im=Image.new('RGBA',(w*32,h*32),(37,37,37,255));rng=random.Random(seed)
    for y,row in enumerate(T):
        for x,t in enumerate(row):art.draw(im,t,x,y,rng,T)
    for y,row in enumerate(F):
        for x,f in enumerate(row):art.draw(im,f,x,y,rng,F)
    for x,y,k in fields:art.draw(im,k,x,y,rng)
    for x,y in graffiti:art.draw(im,'graffiti',x,y,rng)
    for x,y,m in mobs:art.draw(im,m,x,y,rng)
    if scale!=32:im=im.resize((w*scale,h*scale),Image.Resampling.NEAREST)
    return im.convert('RGB')
def main():
    a=argparse.ArgumentParser();a.add_argument('--output',type=Path,required=True);a.add_argument('--scale',type=int,default=32);a.add_argument('--samples',action='store_true');args=a.parse_args()
    args.output.mkdir(parents=True,exist_ok=True);summary={}
    for mod,v,z,l in floor_data(TOWER):
        if args.samples and (v!='v1' or z not in (0,1,3,-1)):continue
        name=f'Luxury-Tower-{v}-z{z}.png';im=raster(l,scale=args.scale);im.save(args.output/name);summary[name]=im.size
    for mod,v,z,l in floor_data(LAB):
        if args.samples and (v!='annex' or z not in (0,-1,-2,1)):continue
        name=f'Blacksite-{v}-z{z}.png';im=raster(l,scale=args.scale);im.save(args.output/name);summary[name]=im.size
    (args.output/'render-report.json').write_text(json.dumps({'pngs':summary,'unresolved':art.missing,'fallbacks':{str(k):v for k,v in art.fallback.items()}},indent=2));print('Rendered',len(summary),'floors; missing:',art.missing)
if __name__=='__main__':main()
