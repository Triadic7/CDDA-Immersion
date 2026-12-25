"""Conservative mapgen-only parking and small-craft activity planning."""
import json,random
from immersion_furnishing import HERE,rect,neighbors
PROTOTYPES={}
for path in sorted((HERE/'data/json/vehicles').glob('*.json')):
    for v in json.loads(path.read_text()):
        if v.get('type')=='vehicle' and v.get('id') and v.get('parts') and not v.get('abstract'):
            PROTOTYPES[v['id']]={(p['x'],p['y']) for p in v['parts']}
LAND={'t_pavement','t_pavement_y'}
WATER={'t_water_sh','t_water_dp','t_swater_sh','t_swater_dp'}
# Only stock vehicles, not rare mod prototypes or high-performance vehicles.
MODELS={'car':(LAND,38),'pickup':(LAND,25),'forklift':(LAND,35),
        'bicycle':(LAND,32),'car_mini':(LAND,35),'canoe':(WATER,24),'kayak':(WATER,30)}
def swept(pos,model):
    r=max(max(abs(x),abs(y)) for x,y in PROTOTYPES[model])+1
    x,y=pos
    return rect(x-r,y-r,x+r,y+r)
def plan(mod,name,z,T,F,protected,objs,seed):
    if z!=0:return []
    rng=random.Random(seed);result=[];blocked=set(protected)|set(F)
    industrial=any(w in name for w in ('shipyard','terminal','auto','factory','plant','industrial','depot','warehouse','recycling','repair','garage','convoy','parking','cargo'))
    marine=mod=='aquatic_expansion' and any(w in name for w in ('shipyard','terminal','yacht','dock','marina','harbor'))
    if industrial:models=['forklift','pickup','car_mini','bicycle']
    elif marine:models=['car','bicycle']
    elif any(w in name for w in ('tower','residential','commercial','evac','checkpoint','home','cottage','office','mall','hotel','parking','garage','shelter','annex','research')):models=['car','car_mini','bicycle']
    else:return []
    if marine:models=['canoe','kayak']+models
    limit=4 if industrial else 2
    for cx,cy in sorted(objs):
        if len(result)>=limit:break
        if objs[cx,cy].get('place_vehicles'):continue
        # Require a continuous open surface and one-tile clearance on every
        # rotation, entirely within a single OMT; choose near a surface edge.
        cells=rect(cx*24,cy*24,cx*24+23,cy*24+23)
        local=list(sorted(cells));rng.shuffle(local)
        for model in models:
            surface,chance=MODELS[model]
            if model not in PROTOTYPES:continue
            candidates=[]
            for pos in local:
                if T.get(pos) not in surface:continue
                area=swept(pos,model)
                if not area<=cells or area&blocked or any(T.get(p) not in surface for p in area):continue
                # Avoid the middle of road-like parking space where possible.
                edge=sum(T.get(n) not in surface for p in area for n in neighbors(p) if n not in area)
                candidates.append((edge,rng.random(),pos,area))
            if not candidates:continue
            _,_,(x,y),area=max(candidates)
            record={'vehicle':model,'x':x-cx*24,'y':y-cy*24,'rotation':rng.choice([0,90,180,270]),'chance':chance,'fuel':-1,'status':1}
            result.append(((cx,cy),record,area));blocked.update(area);break
    return result
