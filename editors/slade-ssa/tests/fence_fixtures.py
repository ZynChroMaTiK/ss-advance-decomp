from catalog import definition
from png_profile import encode
import map_source
from map_fixtures import polygons,text


def populate(root,tool,blocking=True,objects=False):
    m=tool.manifest(root);ns=m['id']
    if objects:
        from sprite_fixtures import populate as sprites
        sprites(root,tool);m=tool.manifest(root)
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    pixels=bytes(28 if x%16<4 or y%32<4 else 0 for y in range(64) for x in range(64))
    tool.write_atomic(root/'images/fence.png',encode(64,64,pixels,palette,True))
    mat=definition('material',ns,'fence')
    mat.update(image='images/fence.png',opacity={'mode':'masked','transparentIndex':0},worldUnitsPerTexel=2)
    path='definitions/material/fence.material.json';tool.write_atomic(root/path,tool.dump(mat));m['assets'][mat['id']]=path
    tool.save_manifest(root,m)
    family_path=root/'definitions/family/main.family.json';family=tool.read_json(family_path)
    family['materials']['fence']=mat['id'];family['aliases']['FENCE']=mat['id'];tool.write_atomic(family_path,tool.dump(family))
    src=polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)],ceilings=[192,160,192])
    portals=[line for line in src['linedef'] if line.get('twosided')]
    for line in portals:
        line['blocking']=blocking
        for side in (line['sidefront'],line['sideback']):src['sidedef'][side]['texturemiddle']='FENCE'
    if objects:src['thing'].append(dict(type=100,x=384,y=128,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=ns+':object/prop'))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(src)))
    return src,mat
