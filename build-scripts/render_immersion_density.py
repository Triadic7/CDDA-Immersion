"""Fixed-seed real-atlas before/after comparison; not runtime emulation."""
import argparse,collections,json,random
from pathlib import Path
from PIL import Image,ImageDraw
from render_immersion_fitout import art,draw_small
from compile_immersion_fitout import ROOT,MODS,selected_groups,stable
from immersion_vehicle_activity import VEHICLE_DEFS,parts
from immersion_furnishing import grid_load
from validate_immersion_density import previous
def render(opt,scale):
    T,F,*_=grid_load({p:o for p,k,o in opt})
    x0=min(x for x,y in T);y0=min(y for x,y in T);w=max(x for x,y in T)-x0+1;h=max(y for x,y in T)-y0+1
    im=Image.new('RGBA',(w*scale,h*scale),(35,35,35,255));draw=draw_small if scale==8 else art.draw
    for D,null in ((T,'t_null'),(F,'f_null')):
        grid=[[D.get((x+x0,y+y0),null) for x in range(w)] for y in range(h)]
        for y,row in enumerate(grid):
            for x,f in enumerate(row):draw(im,f,x,y,random.Random(stable('tile',x,y,f)),grid)
    for (cx,cy),_,o in opt:
        for kind,field in (('place_item','item'),('place_monster','monster'),('place_vehicles','vehicle')):
            for a in o.get(kind,[]):
                if not isinstance(a.get('x'),int) or not isinstance(a.get('y'),int):continue
                ident=a.get(field);rng=random.Random(stable('record',cx,cy,kind,a))
                chance=a.get('chance',100)
                if not isinstance(ident,str) or not isinstance(chance,int) or rng.randrange(100)>=chance:continue
                x=cx*24+a['x']-x0;y=cy*24+a['y']-y0
                if kind!='place_vehicles':
                    if ident in art.tiles:draw(im,ident,x,y,rng)
                    continue
                # Render real vpart sprites in prototype order, not an invented car icon.
                # The precise engine display-part selection and orientation are not emulated.
                if ident not in VEHICLE_DEFS:continue
                rot=a.get('rotation',0)//90;tiles={}
                for p in parts(ident):
                    dx,dy=p['x'],p['y']
                    for _ in range(rot%4):dx,dy=-dy,dx
                    for part in p.get('parts',[p.get('part')]):
                        part=part.get('part') if isinstance(part,dict) else part
                        if isinstance(part,str) and 'vp_'+part in art.tiles:tiles[dx,dy]='vp_'+part
                for (dx,dy),f in tiles.items():
                    if scale==32:art.draw(im,f,x+dx,y+dy,rng,rot=rot)
                    else:draw(im,f,x+dx,y+dy,rng)
    return im.convert('RGB')
def main():
    p=argparse.ArgumentParser();p.add_argument('--base',required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    special={('vertical_cataclysm','ec_vc_residential_v2',4):'Luxury-Tower-Floor4',('lost_prototypes','ec_lp_blacksite',-1):'Blacksite-B1',('megastructures','ec_ms_auto_v1',0):'Automobile-Plant',('aquatic_expansion','ec_aq_shipyard',0):'Industrial-Shipyard',('vertical_cataclysm','ec_vc_parking_v1',0):'Parking-Structure'}
    index=[]
    for mod in MODS:
        old=list(selected_groups(mod,previous(mod,a.base)));new=list(selected_groups(mod,json.loads((ROOT/'data/mods'/mod/'mapgen.json').read_text())))
        candidates=[]
        for (name,z,bs,_),(_,_,as_,_) in zip(old,new):
            for i,(b,c) in enumerate(zip(bs,as_)):
                if not b:continue
                T,F,*_=grid_load({p:o for p,k,o in b});U,G,*_=grid_load({p:o for p,k,o in c})
                count=len(G)-len(F);candidates.append((count,name,z,i,b,c))
        if not candidates:continue
        wanted=[max(candidates,key=lambda e:e[0])]
        wanted += [e for e in candidates if (mod,e[1],e[2]) in special and e[3]==0 and e not in wanted]
        for count,name,z,i,b,c in wanted:
            label=special.get((mod,name,z),mod+'-'+name+'-z'+str(z)+'-v'+str(i+1))
            T,F,*_=grid_load({p:o for p,k,o in b});scale=32 if len(T)<=3000 else 8
            before=render(b,scale);after=render(c,scale)
            sheet=Image.new('RGB',(before.width+after.width+16,max(before.height,after.height)+44),(25,25,25));d=ImageDraw.Draw(sheet)
            d.text((8,8),f'BEFORE | {len(F)} furniture tiles',fill='white');d.text((before.width+24,8),f'AFTER | +{count} furniture tiles',fill='white')
            sheet.paste(before,(0,44));sheet.paste(after,(before.width+16,44));sheet.save(a.output/(label+'.png'),compress_level=4)
            index.append({'file':label+'.png','mod':mod,'name':name,'z':z,'variant':i,'added_furniture':count,'tile_pixels':scale})
        print(mod,len(wanted),flush=True)
    (a.output/'index.json').write_text(json.dumps({'previews':index,'missing':dict(art.missing),'limitations':'Static real atlas terrain/furniture and direct monsters, individual items, approximate prototype-part vehicle overlays; no engine lighting/fog, vehicle damage/part visibility, dynamic spawns, item groups or NPC simulation.'},indent=2))
if __name__=='__main__':main()
