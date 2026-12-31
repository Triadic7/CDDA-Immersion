#!/usr/bin/env python3
"""Compare Immersion location layouts to a known pre-overhaul revision.

Static checks only: bounds, location coverage, old loot/NPC/vehicle placement,
stairs/seams, traversability, explicit guaranteed spawn points and atlas offsets.
Does not run the game. Run with --base <furniture-core commit>.
"""
import argparse, collections, json, pathlib, subprocess, re
from PIL import Image
P=pathlib.Path
MODS='aquatic_expansion better_interiors forgotten_places last_evacuation lost_prototypes megastructures modern_homes renewable_industry specialist_survivors survivor_camp_plus underground_expansion urban_diversity vehicle_engineering_expanded vertical_cataclysm'.split()
a=argparse.ArgumentParser();a.add_argument('--base',required=True);args=a.parse_args()
def read(p):return json.loads(p.read_text())
def old(p):return json.loads(subprocess.check_output(['git','show',args.base+':'+str(p)]))
defs={}
monsters=set()
for p in list(P('data/json/furniture_and_terrain').rglob('*.json'))+[p for m in MODS+['immersion_furniture_core'] for p in P('data/mods',m).glob('*.json')]:
 try:d=read(p)
 except Exception:continue
 for e in d if isinstance(d,list) else [d]:
  if not isinstance(e,dict):continue
  if e.get('type') in ('furniture','terrain'):
   for id in [e.get('id',e.get('abstract'))] if isinstance(e.get('id',e.get('abstract')),str) else e.get('id',[]):
    if isinstance(id,str):defs[id]=e
  if e.get('type')=='MONSTER' and isinstance(e.get('id'),str):monsters.add(e['id'])
for p in P('data/json/monsters').rglob('*.json'):
 for e in read(p):
  if e.get('type')=='MONSTER' and isinstance(e.get('id'),str):monsters.add(e['id'])
def prop(id,k,default=None):
 seen=set()
 while isinstance(id,str) and id in defs and id not in seen:
  seen.add(id);e=defs[id]
  if k in e:return e[k]
  id=e.get('copy-from')
 return default
def fpass(f):return f is None or f=='f_null' or (isinstance(f,str) and prop(f,'move_cost_mod',-1)>=0)
def tpass(t):
 return isinstance(t,str) and (('door' in t and 'frame' not in t) or prop(t,'move_cost',0)>0) and not any(i in t for i in ['open_air','water_dp','swater_dp','lava'])
def cells(o):
 rows=o.get('rows',[]);t=o.get('terrain',{});f=o.get('furniture',{})
 return {(x,y):(t.get(ch,o.get('fill_ter')),f.get(ch)) for y,r in enumerate(rows) for x,ch in enumerate(r)}
def nbr(p):
 x,y=p;return [(x-1,y),(x+1,y),(x,y-1),(x,y+1)]
def comps(points):
 s=set(points);out=[]
 while s:
  p=s.pop();q=[p];c={p}
  for p in q:
   for z in nbr(p):
    if z in s:s.remove(z);q.append(z);c.add(z)
  out.append(c)
 return out
errors=[];counts=collections.Counter();used=set();bad_connect=[]
for m in MODS:
 path=P('data/mods',m,'mapgen.json');before=old(path);after=read(path);assert len(before)==len(after)
 names_with_spawns=set()
 for i,(be,af) in enumerate(zip(before,after)):
  b=be.get('object',{});n=af.get('object',{});label=f'{m}:{i}:{af.get("om_terrain",af.get("nested_mapgen_id"))}'
  if b!=n:counts['changed definitions']+=1
  for key in ['om_terrain','nested_mapgen_id','update_mapgen_id','weight']:
   if be.get(key)!=af.get(key):errors.append(label+' altered '+key)
  for key in ['place_loot','place_items','place_vehicles','place_npcs','place_toilets','place_signs','place_graffiti','place_fields','place_nested']:
   if b.get(key)!=n.get(key):errors.append(label+' altered '+key)
  bs=b.get('place_monster',[]);ns=n.get('place_monster',[])
  if ns[:len(bs)]!=bs:errors.append(label+' changed preexisting monster placements')
  bc=cells(b);nc=cells(n)
  if bc:
   counts['row layouts']+=1
   if bc.keys()!=nc.keys():errors.append(label+' changed layout size');continue
   w=max(x for x,y in bc)+1;h=max(y for x,y in bc)+1
   for (x,y),(t,f) in nc.items():
    oldt,oldf=bc[x,y]
    if isinstance(t,str) and t.startswith('t_imm_') and t not in defs:errors.append(label+' invalid terrain '+t)
    if isinstance(f,str) and f.startswith('f_imm_'):
     used.add(f)
     if f not in defs:errors.append(label+' invalid furniture '+f)
    if oldt!=t and (x in (0,w-1) or y in (0,h-1) or ('roof' in str(oldt) and oldt!='t_floor_noroof') or any(k in str(oldt) for k in ['stairs','ladder','elevator','door','window','open_air','water'])):errors.append(label+' changed seam/transition on '+str((x,y)))
   oldwalk={p for p,(t,f) in bc.items() if tpass(t) and fpass(f)}
   newwalk={p for p,(t,f) in nc.items() if tpass(t) and fpass(f)}
   # Newly blocked sites may be decorative; old remaining nodes must still connect via the new map.
   newcomponents={p:i for i,c in enumerate(comps(newwalk)) for p in c}
   for c in comps(oldwalk):
    labels={newcomponents[p] for p in c if p in newcomponents}
    if len(labels)>1:bad_connect.append((m,i,label, sorted(c-newwalk)));break
  for a in ns[len(bs):]:
   counts['guaranteed additions']+=1
   if a.get('chance')!=100 or a.get('monster') not in monsters:errors.append(label+' invalid baseline spawn '+str(a))
   pos=(a['x'],a['y'])
   if nc:
    t,f=nc.get(pos,(None,None))
    if not tpass(t) or not fpass(f) or f not in (None,'f_null'):errors.append(label+' spawn on invalid tile '+str((pos,t,f)))
   elif a.get('monster')!='mon_zombie_swimmer' or n.get('fill_ter')!='t_water_dp':errors.append(label+' unexpected no-row spawn')
  if af.get('om_terrain') and any(x.get('chance')==100 for x in ns):names_with_spawns.add(str(af['om_terrain']))
 p=P('data/mods',m,'overmap_special.json')
 if p.exists():
  for e in read(p):
   if e.get('type')!='overmap_special':continue
   om=[str(x.get('overmap','')) for x in e.get('overmaps',[])]
   if not om:continue
   counts['specials checked']+=1
   if not any(x in names_with_spawns or x.rsplit('_',1)[0] in names_with_spawns for x in om):errors.append(f'{m} special {e.get("id")} has no guaranteed encounter')
 for e in after:
  for a in e.get('object',{}).get('place_furniture',[]):
   f=a.get('furn')
   if isinstance(f,str) and f.startswith('f_imm_'):used.add(f)
# Validate each PNG's full atlas bounds, including later sheets.
for p in P('data/mods').glob('*/mod_tileset.json'):
 if p.parent.name not in MODS:continue
 for obj in read(p):
  off=0
  for at in obj.get('tiles-new',[]):
   with Image.open(p.parent/at['file']) as im:cap=im.width//at.get('sprite_width',32)*(im.height//at.get('sprite_height',32))
   def check(e):
    for k in ['fg','bg']:
     v=e.get(k)
     for item in v if isinstance(v,list) else [v] if isinstance(v,int) else []:
      v2=item.get('sprite') if isinstance(item,dict) else item
      for idx in v2 if isinstance(v2,list) else [v2]:
       if isinstance(idx,int) and idx>=0 and not off<=idx<off+cap:errors.append(str(p)+' invalid sprite index '+str(idx))
    for child in e.get('additional_tiles',[]):check(child)
   for t in at['tiles']:check(t)
   off+=cap
counts['new furniture IDs used']=len(used)
print(dict(counts));print('Connectivity regressions:',len(bad_connect),'other errors:',len(errors))
for e in errors[:40]:print(e)
for e in bad_connect[:20]:print(e)
P('/tmp/imm_location_validation.json').write_text(json.dumps({'counts':counts,'connectivity':bad_connect,'errors':errors},indent=2))
raise SystemExit(bool(errors or bad_connect))
