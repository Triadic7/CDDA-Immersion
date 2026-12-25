import json,glob,random,re,copy,collections,hashlib
from pathlib import Path
from PIL import Image,ImageDraw
root=Path('data/mods/immersion_furniture_core'); opt=Path('data/mods/immersion_vanilla_furniture')
def save(p,d):p.write_text(json.dumps(d,indent=2,ensure_ascii=False)+'\n')
base={e['id']:e for p in glob.glob('data/json/furniture_and_terrain/*.json') for e in json.load(open(p)) if e.get('type') in ('furniture','terrain') and isinstance(e.get('id'),str)}
catalog=[]
for l in Path(__file__).with_name('immersion_furniture_catalog.txt').read_text().splitlines():
 if l.startswith('['):cat=l[1:-1];continue
 if not l:continue
 name,b,k=l.split('|');id='f_imm_'+re.sub(r'[^a-z0-9]+','_',name)
 assert b in base and base[b].get('bash'),(name,b)
 catalog.append(dict(id=id,name=name,base=b,kind=k,category=cat))
assert len(catalog)==200 and len({r['id'] for r in catalog})==200
save(root/'modinfo.json',[dict(type='MOD_INFO',id='everyday_immersion_furniture_core',name='Immersion Furniture Core',description='Two hundred furniture models, reusable room palettes and RGB fixtures for Immersion.',category='content',dependencies=['dda'])])
save(opt/'modinfo.json',[dict(type='MOD_INFO',id='everyday_immersion_vanilla_furniture',name='Immersion Furniture: Vanilla Interiors',description='Optional weighted alternatives in the standard domestic house palette. Load after other house palette overrides only if preferred.',category='content',dependencies=['dda','everyday_immersion_furniture_core'])])
groups=['IMM_SECTIONAL','IMM_DIVIDER','IMM_BARRIER']
save(root/'connect_groups.json',[dict(type='connect_group',id=g) for g in groups])
furn=[];bybase=collections.defaultdict(list);bycat=collections.defaultdict(list)
for r in catalog:
 id,n,b,k,cat=(r[a] for a in ('id','name','base','kind','category'))
 e={'type':'furniture','id':id,'copy-from':b,'name':n,'description':f'A {n} from before the Cataclysm, with the practical construction and use of its standard counterpart.','looks_like':b}
 g={'section':'IMM_SECTIONAL','partition':'IMM_DIVIDER','barrier':'IMM_BARRIER'}.get(k)
 if g:e.update(connect_groups=g,connects_to=g)
 elif b=='f_lab_bench' and k=='bench':e.update(connect_groups='COUNTER',connects_to='COUNTER')
 if 'connects_to' in e or base[b].get('connects_to'):r['connected']=True
 if 'appliance_convert' in str(base[b].get('examine_action','')):r['appliance_conversion']=True
 furn.append(e);bybase[b].append(id);bycat[cat].append(r)
save(root/'furniture.json',furn)
# Copy complete vanilla construction requirements rather than guessed shortcuts; only safe empty-tile furniture placement.
cons={}
for p in glob.glob('data/json/construction/*.json'):
 for e in json.load(open(p)):
  if e.get('type')=='construction' and e.get('post_terrain') and e.get('pre_special')=='check_empty' and not e.get('post_special') and not e.get('pre_terrain'):
   cons.setdefault(e['post_terrain'],e)
cs=[];cg=[]
for r in catalog:
 if r['base'] not in cons:continue
 e=copy.deepcopy(cons[r['base']]);id=r['id'][2:]
 e.update(id='constr_'+id,group='build_'+id,post_terrain=r['id'])
 cs.append(e);cg.append(dict(type='construction_group',id=e['group'],name='Place or build '+r['name']))
save(root/'construction.json',cg+cs)
# Actual ceiling light terrain variants. Existing working vanilla sources only; brightness inherited.
lights=[]
for name,b,rgb in [
 ('warm_room','t_floor_olight',[255,220,180]),('office','t_floor_olight',[230,240,255]),
 ('lab','t_thconc_floor_olight',[204,235,255]),('emergency','t_thconc_floor_olight',[255,105,85]),
 ('industrial','t_thconc_floor_olight',[255,230,190]),('maritime','t_metal_floor_olight',[205,230,255]),
 ('clinical','t_linoleum_whitefloor_olight',[226,248,240]),('clinical_gray','t_linoleum_gray_floor_olight',[226,248,240]),
 ('industrial_reinforced','t_strconc_floor_olight',[255,230,190])]:
 assert b in base
 id='t_imm_light_'+name
 lights.append({'type':'terrain','id':id,'copy-from':b,'name':base[b]['name'],'description':'A floor beneath a still-functioning '+name.replace('_',' ')+' ceiling fixture.','looks_like':base[b].get('looks_like',b),'light_color':rgb})
save(root/'lighting.json',lights)
# Original pixel models, per-category color palettes and shape-specific silhouettes.
PALS=[('#b0aca0','#817f75','#555950'),('#9a9c91','#666e6b','#414d49'),('#aa9985','#786856','#514536'),('#8a9b97','#617472','#455453'),('#9f8a80','#795e56','#554641'),('#a7ac94','#737c62','#4c5746'),('#8c8f9c','#626572','#41454e'),('#b2b4aa','#85908a','#4b5855')]
D='#343a38'; L='#c3c4b8'; S='#6e7771'
sprites=[]; tiles=[]
def art(r,conn=None):
 name=r['name'];k=r['kind'];seed=int(hashlib.sha256(name.encode()).hexdigest()[:8],16);rng=random.Random(seed)
 a,b,c=PALS[seed%len(PALS)]
 if r['category'] in ('laboratory','medical','bathroom'):a,b,c=PALS[[0,1,3,7][seed%4]]
 if r['category'] in ('industrial','maritime','utilities'):a,b,c=PALS[[1,3,5,6][seed%4]]
 if any(w in name for w in ['wood','oak','walnut','wooden']):a,b,c=PALS[2]
 if 'steel' in name:a,b,c=PALS[1]
 if 'white' in name or 'porcelain' in name:a,b,c=PALS[7]
 im=Image.new('RGBA',(32,32));dr=ImageDraw.Draw(im)
 def rect(q,fill,outline=None):dr.rectangle(q,fill=fill,outline=outline)
 def ln(q,col,width=1):dr.line(q,fill=col,width=width)
 def el(q,col,outline=None):dr.ellipse(q,fill=col,outline=outline)
 def box(x,y,w,h,dep=4,col=None):
  aa,bb,cc=col or (a,b,c)
  rect((x,y,x+w-1,y+h-1),D);rect((x+1,y+1,x+w-2,y+h-dep-1),aa);ln((x+1,y+1,x+w-2,y+1),L)
  rect((x+1,y+h-dep,x+w-2,y+h-2),bb);ln((x+1,y+h-2,x+w-2,y+h-2),cc)
 def legs(x,y,w,h=4):
  for i in [x,x+w-2]:rect((i,y,i+1,min(31,y+h)),D);ln((i,y,i,min(31,y+h-1)),b)
 def screen(x,y,w,h):
  rect((x,y,x+w-1,y+h-1),D);rect((x+1,y+1,x+w-2,y+h-2),'#536658');ln((x+2,y+2,x+w-3,y+2),'#879689')
  if w>8:ln((x+2,y+h-3,x+4,y+h-3),'#a5ad91')
 def vent(x,y,w,h):
  rect((x,y,x+w-1,y+h-1),D)
  for yy in range(y+1,y+h-1,2):ln((x+1,yy,x+w-2,yy),b)
 def controls(x,y,w):
  for z in range(x,x+w,3):dr.point((z,y),fill=['#b6a476','#ae7562','#8c9c77'][z%3])
 def pipe(points):ln(points,D,4);ln(points,b,2);ln(points,a)
 def label(x,y,w=5):rect((x,y,x+w-1,y+3),'#c0bca9');ln((x+1,y+1,x+w-2,y+1),c)
 w=22+2*(seed%3);x=(32-w)//2
 if conn is not None:
  # Connected edges are drawn as contiguous material; orientation variants use exact quarter turns.
  arms=conn
  for q in [(7,7,24,24)]+([(7,0,24,8)] if 'N' in arms else [])+([(23,7,31,24)] if 'E' in arms else [])+([(7,23,24,31)] if 'S' in arms else [])+([(0,7,8,24)] if 'W' in arms else []):
   rect(q,D);xx,yy,xx2,yy2=q;rect((xx+(xx>0),yy+(yy>0),xx2-(xx2<31),yy2-(yy2<31)),a);ln((xx+(xx>0),yy2-(yy2<31),xx2-(xx2<31),yy2-(yy2<31)),b)
  if k=='sink':el((10,10,21,21),c,D);el((12,12,19,19),b);pipe([(16,12),(16,8),(20,8)])
  elif k=='section':rect((9,9,22,14),b,D);rect((9,15,22,22),a,D)
  elif k=='plant':rect((9,9,22,22),'#655c49');el((11,10,20,20),'#718266',D)
  elif k in ('barrier','partition'):ln((8,15,23,15),c,3);ln((8,16,23,16),L)
  elif k=='checkout':screen(10,10,12,7);rect((12,19,21,21),c)
  else:ln((9,11,22,11),L);ln((9,21,22,21),b)
 elif k in ('chair','ottoman'):
  w=15+seed%6;x=(32-w)//2;legs(x+1,24,w-2,3);box(x,6,w,20,4)
  rect((x+2,8,x+w-3,15),b,D);rect((x+3,16,x+w-4,22),a,D)
  if k=='chair' and ('arm' in name or 'recliner' in name or seed%2):rect((x,14,x+3,23),b,D);rect((x+w-4,14,x+w-1,23),b,D)
  if k=='ottoman':box(x,12,w,14,4)
 elif k in ('sofa','section'):
  legs(4,25,24,2);box(3,7,26,20,5)
  rect((5,8,26,13),b,D)
  for xx in [5,12,19]:rect((xx,15,xx+6,22),a,D)
  rect((3,13,6,24),b,D);rect((25,13,28,24),b,D)
  if 'bench' in name:
   for yy in (10,14,18):ln((5,yy,26,yy),c)
 elif k in ('table','round','glass','bench','counter','desk','checkout','printer','board'):
  legs(x+1,24,w-2,4);box(x,7,w,18,5)
  if k=='round':im.paste((0,0,0,0),(0,0,32,23));el((5,5,26,25),D);el((6,6,25,22),a);ln((10,8,20,8),L)
  if k=='glass':rect((x+2,9,x+w-3,20),'#829692',D);ln((x+3,10,x+w-4,10),'#bbcbc4')
  if k in ('desk','checkout','printer'):screen(x+2,8,10,8);rect((x+w-10,11,x+w-3,16),'#b5b3a2',D);ln((x+3,20,x+w-3,20),c)
  if k=='printer':box(x+3,7,14,11,3);rect((x+5,9,x+14,12),'#c7c5b4',D)
  if k=='bench':vent(x+2,20,w-4,4);rect((x+3,10,x+7,14),c);ln((x+11,13,x+w-4,13),D)
  if k=='board':
   box(x,3,w,20,3);rect((x+2,5,x+w-3,16),c)
   for xx in range(x+4,x+w-4,5):ln((xx,7,xx,13),L,2)
 elif k in ('media','cabinet','shelf','display','fridge','freezer','oven','washer','arcade','speaker','piano','panel','vent'):
  box(x,4,w,24,6)
  if k in ('fridge','cabinet','freezer'):
   rect((x+2,7,x+w-3,20),b,D);ln((16,7,16,20),c)
   if k=='fridge':ln((x+3,14,x+w-4,14),D)
   for xx in (x+4,x+w-5):ln((xx,9,xx,13),L)
  elif k in ('media','arcade','piano'):
   if k=='piano':
    rect((x+2,13,x+w-3,20),'#c3c2b2',D)
    for xx in range(x+4,x+w-3,3):ln((xx,13,xx,18),D)
   else:screen(x+3,7,w-6,11);controls(x+5,21,w-9)
   vent(x+2,23,w-4,3)
  elif k in ('washer','oven','speaker'):
   if k=='oven':
    for xx in (x+5,x+w-10):
     el((xx,6,xx+5,11),D,b);el((xx,13,xx+5,18),D,b)
   else:el((x+4,7,x+w-5,21),D);el((x+6,9,x+w-7,19),b,D)
   controls(x+4,24,w-6)
  elif k in ('vent','panel'):vent(x+3,7,w-6,12);controls(x+4,22,w-8)
  else:
   rect((x+2,6,x+w-3,20),c,D)
   for yy in (10,15,20):ln((x+3,yy,x+w-4,yy),a,2)
   if k=='display':ln((x+4,7,x+4,19),'#aebdb5');ln((x+5,7,x+w-4,7),'#b1c2b9')
 elif k in ('sink','toilet','tub','shower','mirror','iv','exam','bed','bunk'):
  if k=='sink':
   legs(7,24,18,3);box(4,9,24,17,5);el((8,11,23,20),c,D);el((10,12,21,18),b);pipe([(16,13),(16,7),(21,7)])
   if 'double' in name:el((7,11,14,20),c,D);el((17,11,24,20),c,D)
  elif k=='toilet':
   box(9,3,14,10,3);el((7,11,25,26),D);el((8,12,24,24),a);el((12,15,20,21),c,D)
  elif k in ('tub','shower'):
   box(4,3,24,26,4);rect((7,6,24,24),b,D);rect((9,8,22,22),a)
   if k=='shower':vent(10,18,12,5);pipe([(8,21),(8,7),(18,7),(18,10)])
   else:pipe([(16,8),(16,5),(21,5)]);rect((17,21,19,22),c)
  elif k=='mirror':box(5,3,22,26,3);rect((8,6,23,23),'#94a49f',D);ln((9,21,22,8),'#c0c9c0')
  elif k=='iv':pipe([(16,26),(16,4),(24,4),(24,7)]);ln((9,26,23,26),D,3);rect((19,6,24,14),a,D);ln((22,14,22,21),b)
  else:
   legs(6,26,20,3);box(5,3,22,25,5);rect((7,5,24,11),'#c1c1b0',D);rect((7,12,24,23),a,D)
   for yy in (14,18,22):ln((8,yy,23,yy),b)
   if k=='exam':rect((12,5,19,11),b,D);ln((7,15,24,15),D)
   if k=='bunk':ln((6,4,6,25),D,2);ln((25,4,25,25),D,2);ln((23,12,23,27),D,2)
 elif k in ('statue','plant','flag','lamp','rail','partition','barrier','cleat','detector'):
  if k=='plant':
   box(8,17,16,12,4);el((5,3,26,23),'#65775e',D)
   for _ in range(12):
    xx=rng.randrange(8,24);yy=rng.randrange(5,20);el((xx,yy,xx+3,yy+3),rng.choice(['#879579','#526a52','#a0a68a']))
  elif k=='statue':
   box(8,22,16,6,3);el((12,4,20,12),a,D);dr.polygon([(10,12),(22,12),(23,21),(9,21)],fill=b,outline=D);ln((12,13,12,20),L)
  elif k in ('flag','lamp','rail'):
   el((8,23,24,28),b,D);pipe([(16,25),(16,5)])
   if k=='lamp':dr.polygon([(10,6),(22,6),(26,14),(6,14)],fill=a,outline=D);ln((7,13,25,13),L)
   elif k=='flag':rect((17,5,27,16),a,D);ln((18,8,26,8),b)
   else:pipe([(6,24),(6,7),(26,7),(26,24)]);ln((9,10,23,10),L)
  elif k=='detector':rect((5,4,10,27),b,D);rect((22,4,27,27),b,D);box(5,3,23,7,3);controls(12,7,10)
  elif k=='cleat':box(6,19,20,8,3);rect((9,11,13,21),b,D);rect((19,11,23,21),b,D);box(6,9,20,5,2)
  else:
   box(3,10,26,16,5);rect((4,12,27,21),b,D)
   for xx in range(5,26,5):ln((xx,13,xx,21),c)
   if k=='barrier':
    for xx in range(5,27,3):ln((xx,16,min(xx+3,27),13),'#bcaa76' if xx%2 else c,1)
 else:
  # Machinery families with differentiated tools, controls and silhouettes.
  box(3,21,26,7,3);box(x,6,w,18,5)
  if k in ('console','radar','analyzer','scope','hood','specimen','pod','centrifuge'):
   if k in ('pod','hood'):
    rect((x+3,5,x+w-4,20),'#5b7169',D);ln((x+4,6,x+4,18),'#a9b5a6');rect((x+6,8,x+w-7,17),b,D)
   elif k=='specimen':
    for xx in range(x+3,x+w-6,6):rect((xx,5,xx+4,17),'#7b8a70',D);ln((xx+1,6,xx+1,15),L)
   elif k in ('radar','centrifuge'):
    el((x+4,6,x+w-5,18),D);el((x+6,8,x+w-7,16),'#6f887c',D);ln((16,12,21,8),L)
   elif k=='scope':pipe([(x+5,19),(x+5,8),(16,8),(16,13)]);el((17,11,23,18),b,D);rect((14,20,24,22),c,D)
   else:screen(x+3,7,w-6,10)
   controls(x+3,21,w-6)
  elif k in ('winch','reel','pump','tank'):
   el((x+2,7,x+w-3,20),b,D);el((x+6,10,x+w-7,17),c,D)
   if k in ('pump','tank'):pipe([(23,10),(23,4),(28,4)]);pipe([(24,19),(28,19),(28,25)])
   else:
    for yy in (10,13,16,19):ln((x+4,yy,x+w-5,yy),a)
  elif k in ('lathe','conveyor','saw','press','arm'):
   if k=='arm':pipe([(7,21),(10,9),(19,5),(24,12)]);el((7,7,13,13),b,D);el((17,3,23,9),b,D);rect((23,12,26,16),c,D)
   elif k=='press':rect((6,4,9,23),c,D);rect((22,4,25,23),c,D);box(5,4,22,6,3);pipe([(16,9),(16,19)]);box(10,19,12,4,2)
   elif k=='saw':el((11,8,22,19),a,D);ln((16,8,16,19),c)
   else:
    for xx in range(7,25,3):ln((xx,9,xx,19),c,2)
   controls(7,23,18)
  elif k=='pool':
   rect((5,6,26,23),'#61745e',D)
   for pos in [(6,7),(25,7),(6,22),(25,22),(16,7),(16,22)]:dr.point(pos,fill=D)
   ln((10,20,22,9),'#bfb39a')
  elif k=='treadmill':rect((8,9,23,24),c,D);ln((9,10,22,10),b);screen(12,4,9,6)
  else:vent(x+3,8,w-6,11);controls(x+4,23,w-8)
 # Sparse hand-pixel-style wear, never alpha outside silhouettes.
 px=im.load()
 for yy in range(32):
  for xx in range(32):
   rr,gg,bb,aa=px[xx,yy]
   if aa and min(rr,gg,bb)>65 and rng.random()<.055:
    d=rng.choice([-7,-4,4,7]);px[xx,yy]=(rr+d,gg+d,bb+d,aa)
 return im
def add(im):sprites.append(im);return len(sprites)-1
for r in catalog:
 idx=add(art(r));tile=dict(id=r['id'],fg=idx,rotates=False)
 if r.get('connected'):
  # The engine follows vanilla's six named multitile cases; include all rotations.
  tile.update(multitile=True,additional_tiles=[])
  shapes={'center':['NESW'],'corner':['NE','ES','SW','WN'],'t_connection':['NES','ESW','SWN','WNE'],'edge':['NS','EW'],'end_piece':['N','E','S','W'],'unconnected':['']}
  for kind,arms in shapes.items():
   inds=[add(art(r,v)) if v else idx for v in arms]
   tile['additional_tiles'].append(dict(id=kind,fg=inds[0] if len(inds)==1 else inds))
 tiles.append(tile)
atlas=Image.new('RGBA',(32*16,32*((len(sprites)+15)//16)))
for i,im in enumerate(sprites):atlas.alpha_composite(im,((i%16)*32,(i//16)*32))
(root/'mod_tileset').mkdir(exist_ok=True);atlas.save(root/'mod_tileset/furniture.png')
save(root/'mod_tileset.json',[{'type':'mod_tileset','compatibility':['UltiCa','UltimateCataclysm','Chibi_Ultica','Chibi Ultica'],'tiles-new':[{'file':'mod_tileset/furniture.png','sprite_width':32,'sprite_height':32,'tiles':tiles}]}])
# 1 reusable weighted pool per vanilla base, plus 17 themed collections. Palettes are named, no global replacement unless optional pack enabled.
def pool(b,ids):return [[b,6]]+[[i,2] for i in ids]
palettes=[]
for b,ids in sorted(bybase.items()):palettes.append(dict(type='palette',id='imm_pool_'+b[2:],furniture={'F':pool(b,ids)}))
for cat,rs in bycat.items():
 groups2=collections.defaultdict(list)
 for r in rs:groups2[r['base']].append(r['id'])
 palettes.append(dict(type='palette',id='imm_theme_'+cat,furniture={chr(65+i):pool(b,ids) for i,(b,ids) in enumerate(groups2.items())}))
save(root/'palettes.json',palettes)
# Square nested, furniture-only room fitouts with no walls or terrain changes. Distinct role anchors.
templates=[]
roles={
 'living':('f_sofa','f_coffee_table','f_armchair','f_entertainment_center','f_floor_lamp'),
 'bedroom':('f_bed','f_dresser','f_wardrobe','f_floor_lamp','f_chair'),
 'kitchen':('f_counter','f_sink','f_fridge','f_oven','f_table'),
 'bathroom':('f_toilet','f_sink','f_bathtub','f_shower','f_bigmirror'),
 'office':('f_desk','f_chair','f_table','f_filing_cabinet','f_armchair'),
 'meeting':('f_table_fancy','f_chair','f_chair','f_desk','f_floor_lamp'),
 'laboratory':('f_lab_bench','f_centrifuge','f_fume_hood','f_control_station','f_eyewash'),
 'containment':('f_machinery_heavy','f_lab_bench','f_control_station','f_exam_chair','f_eyewash'),
 'medical':('f_bed','f_exam_chair','f_IV_pole','f_control_station','f_sink'),
 'workshop':('f_workbench','f_drill_press','f_air_compressor','f_metal_table','f_chair'),
 'machine_room':('f_machinery_light','f_machinery_heavy','f_control_station','f_workbench','f_air_compressor'),
 'retail':('f_counter','f_glass_cabinet','f_mannequin','f_table','f_chair'),
 'reception':('f_counter','f_desk','f_chair','f_sofa','f_indoor_plant'),
 'dining':('f_table','f_chair','f_counter','f_sofa','f_sink'),
 'bridge':('f_control_station','f_control_station','f_metal_bench','f_desk','f_chair'),
 'deck_workshop':('f_machinery_light','f_workbench','f_metal_table','f_control_station','f_metal_bench'),
 'security':('f_desk','f_chair','f_control_station','f_metal_detector','f_metal_bench'),
 'utility':('f_water_heater','f_air_filter','f_control_station','f_electrical_conduit','f_metal_table'),
 'recreation':('f_arcade_machine','f_pool_table','f_treadmill','f_sofa','f_chair'),
 'survivor':('f_makeshift_bed','f_workbench','f_bench_wooden','f_table','f_chair')}
for role,bs in roles.items():
 for v in range(4):
  size=5 if v<2 else 7
  layouts=[[(0,0),(2,0),(4,0),(0,3),(4,3)],[(0,1),(0,3),(4,1),(4,3),(2,0)],[(1,1),(3,1),(5,1),(1,5),(5,5)],[(1,1),(1,3),(5,1),(5,3),(3,5)]]
  rows=[list('.'*size) for _ in range(size)];f={}
  for i,((x,y),b) in enumerate(zip(layouts[v],bs)):
   ch=chr(65+i);rows[y][x]=ch;f[ch]=pool(b,bybase[b]) if bybase[b] else b
  templates.append({'type':'mapgen','method':'json','nested_mapgen_id':'imm_room_'+role+'_'+str(v+1),'object':{'mapgensize':[size,size],'rows':[''.join(r) for r in rows],'furniture':f}})
save(root/'room_templates.json',templates)
# Optional vanilla palette replacement: same full palette ID and all inherited mappings, only safe direct assignments.
p=Path('data/json/mapgen_palettes/house_general_palette.json')
src=next(e for e in json.load(open(p)) if e.get('id')=='standard_domestic_palette_no_items')
pal=copy.deepcopy(src);n=0
domestic={'residential','kitchen','bathroom','bedroom','decorative','outdoor'}
for ch,b in pal['furniture'].items():
 if isinstance(b,str):
  ids=[r['id'] for r in catalog if r['base']==b and r['category'] in domestic]
  if ids:pal['furniture'][ch]=pool(b,ids);n+=1
save(opt/'house_palette.json',[pal])
# Catalog in human-readable docs, not game JSON (avoid unknown type loader).
doc=Path('docs/immersion/FURNITURE_CATALOG.md')
doc.write_text('# Furniture catalog — 200 base models\n\nNative 32 px, inherited vanilla mechanics. Specialized machinery is decorative unless its referenced vanilla base implements an interaction.\n\n| Category | Furniture | Vanilla reference | Connected |\n| --- | --- | --- | --- |\n'+''.join(f"| {r['category']} | {r['name']} | `{r['base']}` | {'yes' if r.get('connected') else '—'} |\n" for r in catalog))
print('catalog',len(catalog),'sprites',len(sprites),'connected',sum(bool(r.get('connected')) for r in catalog),'construction',len(cs),'palettes',len(palettes),'templates',len(templates),'vanilla slots',n)
