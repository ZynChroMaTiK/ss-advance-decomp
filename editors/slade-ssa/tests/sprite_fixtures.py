from catalog import definition
from png_profile import encode
import map_source
from map_fixtures import polygons, text


def populate(root,tool):
    m=tool.manifest(root);ns=m['id']
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    pixels=bytes(24 if 4 <= x < 28 and 2 <= y < 32 else 0 for y in range(32) for x in range(32))
    tool.write_atomic(root/'images/prop.png',encode(32,32,pixels,palette,True))
    sprite=definition('sprite',ns,'prop');sprite.update(image='images/prop.png',worldSize=[64,64])
    obj=definition('object',ns,'prop');obj.update(sprite=sprite['id'])
    for kind,value in (('sprite',sprite),('object',obj)):
        path=f'definitions/{kind}/prop.{kind}.json';tool.write_atomic(root/path,tool.dump(value));m['assets'][value['id']]=path
    tool.save_manifest(root,m)
    source=polygons([[(0,0),(0,256),(768,256),(768,0)]])
    source['thing'].append(dict(type=100,x=320,y=128,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=obj['id']))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    return source,obj,sprite
