import json, random, collections, pathlib, functools, re
from PIL import Image
R=pathlib.Path(__file__).resolve().parents[1]
D=R/'data/mods'
def read(p): return json.loads(p.read_text())
atlas=[]; tiles={}; missing=collections.Counter(); fallback=collections.Counter()
def load_config(path):
    data=read(path)
    for conf in (data if isinstance(data,list) else [data]):
        offset=0; sheets=[]
        for a in conf['tiles-new']:
            im=Image.open(path.parent/a['file']).convert('RGBA')
            w,h=a.get('sprite_width',32),a.get('sprite_height',32)
            cols=im.width//w; count=cols*(im.height//h)
            sheets.append((offset,offset+count,im,w,h,cols,a.get('sprite_offset_x',0),a.get('sprite_offset_y',0)))
            offset+=count
        g=len(atlas); atlas.append(sheets)
        for a in conf['tiles-new']:
            for v in a['tiles']:
                for i in v['id'] if isinstance(v['id'],list) else [v['id']]: tiles[i]=(g,v)
load_config(R/'gfx/UltimateCataclysm/tile_config.json')
for mod in ['immersion_furniture_core','vertical_cataclysm','aquatic_expansion','megastructures','lost_prototypes']:
    load_config(D/mod/'mod_tileset.json')
defs={}
for path in list((R/'data/json/furniture_and_terrain').rglob('*.json'))+list((D/'immersion_furniture_core').glob('*.json'))+list((D/'aquatic_expansion').glob('*.json'))+list((D/'vertical_cataclysm').glob('*.json'))+list((D/'megastructures').glob('*.json'))+list((D/'lost_prototypes').glob('*.json')):
    if path.name=='mod_tileset.json':continue
    for o in read(path):
        if not isinstance(o,dict):continue
        if o.get('type') not in ['terrain','furniture','MONSTER','monstergroup']:continue
        i=o.get('id',o.get('abstract'))
        if isinstance(i,str):defs[i]=o
@functools.lru_cache(None)
def props(i):
    d=defs.get(i,{})
    parent=d.get('copy-from')
    return (props(parent)|d) if parent and parent!=i else d
@functools.lru_cache(None)
def resolve(i):
    if i in tiles:return i
    seen={i}; p=i
    while p:
        d=props(p); p=d.get('looks_like')
        if p in tiles:
            fallback[(i,p)]+=1
            return p
        if p in seen:break
        seen.add(p)
    missing[i]+=1
    return 'unknown'
@functools.lru_cache(None)
def crop(g,n):
    for lo,hi,im,w,h,c,ox,oy in atlas[g]:
        if lo<=n<hi:
            j=n-lo; x=j%c*w; y=j//c*h
            return im.crop((x,y,x+w,y+h)),ox,oy
    raise ValueError(('sprite absent',g,n))
def as_set(a):return {a} if isinstance(a,str) else set(a or [])
@functools.lru_cache(None)
def connects(i):return as_set(props(i).get('connects_to'))
@functools.lru_cache(None)
def memberships(i):return as_set(props(i).get('connect_groups'))
masks={0:('unconnected',0),15:('center',0),8:('end_piece',2),4:('end_piece',3),2:('end_piece',1),1:('end_piece',0),9:('edge',0),6:('edge',1),12:('corner',2),10:('corner',1),3:('corner',0),5:('corner',3),14:('t_connection',2),11:('t_connection',1),7:('t_connection',0),13:('t_connection',3)}
dirs=[(0,1),(1,0),(-1,0),(0,-1)]
def connection(grid,x,y,i):
    c=connects(i); flags=as_set(props(i).get('flags')); v=0
    for n,(dx,dy) in enumerate(dirs):
        xx=x+dx;yy=y+dy
        if 0<=yy<len(grid) and 0<=xx<len(grid[0]):
            other=grid[yy][xx]
            if (c and c&memberships(other)) or (not c and i==other and 'NO_SELF_CONNECT' not in flags):v|=1<<n
    return masks[v]
def pick(a,rot,rng):
    if isinstance(a,int):return a,True
    if isinstance(a,dict):return pick(a['sprite'],rot,rng)
    if not a:return None,False
    if isinstance(a[0],dict):
        a=rng.choices(a,weights=[v.get('weight',1) for v in a],k=1)[0]['sprite']
        return pick(a,rot,rng)
    return a[rot%len(a)],len(a)==1
def draw(im,i,x,y,rng,grid=None,sub=None,rot=0):
    if i in (None,'f_null','t_null'):return
    g,d=tiles[resolve(i)]
    if grid is not None:sub,rot=connection(grid,x,y,i)
    if d.get('multitile') and sub:
        sd=next((a for a in d.get('additional_tiles',[]) if a['id']==sub),None)
        if sd: d=d|sd
    for k in ('bg','fg'):
        if k not in d:continue
        s,single=pick(d[k],rot,rng)
        if s is None:continue
        p,ox,oy=crop(g,s)
        if single and rot and d.get('rotates',d.get('multitile',False)) and p.width==p.height:
            p=p.rotate(90*(rot%4))
        im.alpha_composite(p,(x*32+ox,y*32+oy))
def coord(v,rng):return rng.randint(*v) if isinstance(v,list) else v
def run(mod,pattern,w,h,name):
    rng=random.Random(12345); srng=random.Random(12345); vrng=random.Random(12345); art=random.Random(12345)
    entries=collections.defaultdict(list)
    for o in read(D/mod/'mapgen.json'):
        for t in ([o.get('om_terrain')] if isinstance(o.get('om_terrain'),str) else o.get('om_terrain',[])):
            if isinstance(t,str) and (m:=re.fullmatch(pattern,t)):entries[tuple(map(int,m.groups()))].append(o)
    T=[['t_null']*(w*24) for _ in range(h*24)]; F=[['f_null']*(w*24) for _ in range(h*24)]; fields=[['']*(w*24) for _ in range(h*24)]
    mons=[]; graf=[]; vehicles=[]; variants=collections.Counter(); counts=collections.Counter()
    for cy in range(h):
        for cx in range(w):
            opts=entries[cx,cy]; selected=rng.choices(range(len(opts)),weights=[a.get('weight',1000) for a in opts],k=1)[0]
            variants[selected+1]+=1
            ob=opts[selected]['object']; assert not set(ob)&{'palettes','place_nested','nested','mapping','rotation'},ob.keys()
            assert len(ob['rows'])==24 and all(len(r)==24 for r in ob['rows'])
            for yy,row in enumerate(ob['rows']):
                for xx,c in enumerate(row):
                    t=ob.get('terrain',{}).get(c,ob['fill_ter']); f=ob.get('furniture',{}).get(c,'f_null')
                    assert isinstance(t,str) and isinstance(f,str)
                    T[cy*24+yy][cx*24+xx]=t; F[cy*24+yy][cx*24+xx]=f
            for k in ['place_monster','place_fields','place_graffiti','place_vehicles','place_items','place_loot','place_signs']:
                for s in ob.get(k,[]):
                    counts[k]+=1
                    if k in ['place_items','place_loot','place_signs']:continue
                    roll=vrng if k=='place_vehicles' else srng
                    if roll.randrange(100)>=s.get('chance',100):continue
                    x=cx*24+coord(s['x'],roll);y=cy*24+coord(s['y'],roll)
                    if k=='place_fields':fields[y][x]=s['field']
                    elif k=='place_graffiti':graf.append((x,y))
                    elif k=='place_vehicles':vehicles.append((x,y,s))
                    elif k=='place_monster':
                        i=s.get('monster')
                        if not i:
                            opts=defs[s['group']]['monsters']; i=roll.choices(opts,weights=[v['weight'] for v in opts],k=1)[0]['monster']
                        mons.append((x,y,i))
    im=Image.new('RGBA',(w*24*32,h*24*32),(0,0,0,255))
    print(name,'variants',variants,'placements',counts,'monsters',len(mons),'vehicles',[(x,y,s['vehicle']) for x,y,s in vehicles],flush=True)
    for y,row in enumerate(T):
        for x,t in enumerate(row):draw(im,t,x,y,art,T)
    for y,row in enumerate(F):
        for x,f in enumerate(row):draw(im,f,x,y,art,F)
    for y,row in enumerate(fields):
        for x,f in enumerate(row):
            if f:draw(im,f,x,y,art,fields)
    for x,y in graf:draw(im,'graffiti',x,y,art)
    if vehicles:
        protos={v['id']:v for v in read(D/mod/'vehicles.json')}
        for x,y,s in vehicles:
            # Static undamaged cutaway of actual parts; roof hidden, independent of collision or vehicle damage.
            assert s.get('rotation',0)==0
            for p in protos[s['vehicle']]['parts']:
                for part in p['parts']:
                    part=part['part'] if isinstance(part,dict) else part
                    base,_,variant=part.partition('#')
                    if base=='roof':continue
                    ii='vp_'+base+('_'+variant if variant else '')
                    if ii not in tiles:ii='vp_'+base
                    if ii in tiles:draw(im,ii,x+p['x'],y+p['y'],art)
                    else:missing[ii]+=1
    for x,y,i in mons:draw(im,i,x,y,art)
    out=OUT/name
    im.convert('RGB').save(out,compress_level=5)
    print('written',out,im.size,'fallbacks',fallback,'missing',missing,flush=True)
    print('unique furniture',len(set(f for row in F for f in row if f!='f_null')),'furniture cells',sum(f!='f_null' for row in F for f in row),flush=True)
if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description='Static actual-atlas renders; no runtime lighting or loot.')
    parser.add_argument('--output',type=pathlib.Path,required=True)
    args=parser.parse_args(); OUT=args.output; OUT.mkdir(parents=True,exist_ok=True)
    run('vertical_cataclysm',r'ec_vc_residential_v2_(\d+)_(\d+)_z4',2,2,'Architecture-Tower-Floor4.png')
    run('megastructures',r'ec_ms_auto_v1_(\d+)_(\d+)_z0',5,6,'Architecture-Automobile-Plant.png')
    run('lost_prototypes',r'ec_lp_blacksite_(\d+)_(\d+)_g',3,3,'Architecture-Blacksite.png')
    run('aquatic_expansion',r'ec_aq_shipyard_(\d+)_(\d+)_0',7,6,'Architecture-Shipyard.png')
