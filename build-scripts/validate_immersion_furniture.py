#!/usr/bin/env python3
"""Static checks for furniture catalog, inheritance, sprite references and reusable fitouts."""
import json
from pathlib import Path
from collections import Counter
from PIL import Image

root=Path('data/mods/immersion_furniture_core')
def read(name): return json.loads((root/name).read_text())
base={}
for p in Path('data/json/furniture_and_terrain').glob('*.json'):
    for e in json.loads(p.read_text()):
        if isinstance(e.get('id'),str): base[e['id']]=e
furniture=read('furniture.json')
ids={e['id'] for e in furniture}
assert len(ids)==len(furniture)==200
for e in furniture:
    assert e['copy-from'] in base and base[e['copy-from']].get('bash'),e['id']
for e in read('lighting.json'):
    assert base[e['copy-from']]['light_emitted']>0
    assert len(e['light_color'])==3 and all(0<=x<=255 for x in e['light_color'])
for e in read('construction.json'):
    if e['type']=='construction': assert e['post_terrain'] in ids
config=read('mod_tileset.json')[0]['tiles-new'][0]
with Image.open(root/config['file']) as im:
    assert im.mode=='RGBA' and im.width%32==im.height%32==0
    capacity=im.width//32*(im.height//32)
    assert {t['id'] for t in config['tiles']}==ids
    for t in config['tiles']:
        entries=[t]+t.get('additional_tiles',[])
        if t.get('multitile'): assert {e['id'] for e in entries[1:]}=={'center','corner','t_connection','edge','end_piece','unconnected'}
        for e in entries:
            for idx in e['fg'] if isinstance(e['fg'],list) else [e['fg']]:
                assert 0<=idx<capacity
                x,y=idx%(im.width//32)*32,idx//(im.width//32)*32
                assert im.crop((x,y,x+32,y+32)).getbbox()
valid=ids|base.keys()
def check_furniture(o):
    for value in o.get('furniture',{}).values():
        for v in [value] if isinstance(value,str) else value:
            assert (v[0] if isinstance(v,list) else v) in valid
for e in read('palettes.json'):check_furniture(e)
templates=read('room_templates.json')
assert len(templates)==80 and len({e['nested_mapgen_id'] for e in templates})==80
for e in templates:
    o=e['object'];w,h=o['mapgensize']
    assert w==h==len(o['rows']) and all(len(r)==w for r in o['rows'])
    check_furniture(o)
print(f'Validated {len(ids)} destructible furniture IDs, {len(templates)} nested layouts, {len(read("palettes.json"))} palettes, {capacity} atlas slots and all referenced sprite cells')
