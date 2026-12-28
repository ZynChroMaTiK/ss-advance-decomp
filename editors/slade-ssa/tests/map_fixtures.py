"""Small original-content-free authoring fixtures shared with native tests."""
import json


def polygons(polys, floors=None, ceilings=None, start=(128,128), angle=0):
    source = {k:[] for k in ('vertex','linedef','sidedef','sector','thing')}
    coordinates, edges = {}, {}
    def vertex(p):
        if p not in coordinates:
            coordinates[p] = len(source['vertex'])
            source['vertex'].append(dict(x=p[0],y=p[1],user_ssa_id=f'v{len(coordinates)}'))
        return coordinates[p]
    for sector,poly in enumerate(polys):
        source['sector'].append(dict(heightfloor=floors[sector] if floors else 0,
            heightceiling=ceilings[sector] if ceilings else 192,texturefloor=f'SSA{8+sector:03}',
            textureceiling=f'SSA{16+sector:03}',lightlevel=255,user_ssa_id=f'sector{sector}'))
        for j,a in enumerate(poly):
            b = poly[(j+1)%len(poly)]; v1,v2 = vertex(a),vertex(b)
            index = len(source['sidedef'])
            side = dict(sector=sector,texturemiddle='SSAWALL',texturetop='-',texturebottom='-',user_ssa_id=f'side{index}')
            source['sidedef'].append(side)
            if (v2,v1) in edges:
                line = source['linedef'][edges[(v2,v1)]]
                assert 'sideback' not in line
                line.update(sideback=index,twosided=True,blocking=False)
                for s in (side,source['sidedef'][line['sidefront']]):
                    s.update(texturemiddle='-',texturetop='SSAWALL',texturebottom='SSAWALL')
            else:
                edges[v1,v2] = len(source['linedef'])
                source['linedef'].append(dict(v1=v1,v2=v2,sidefront=index,blocking=True,user_ssa_id=f'line{len(edges)}'))
    source['thing'].append(dict(x=start[0],y=start[1],angle=angle,type=1,user_ssa_id='start'))
    return source


def text(source):
    result = 'namespace = "SSA";\n'
    for kind,items in source.items():
        for obj in items:
            result += kind + ' { ' + ' '.join(f'{k} = {json.dumps(v)};' for k,v in obj.items()) + ' }\n'
    return result


def corridor():
    return polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)], [0,16,0],[192,160,192])


def split_layout():
    # Four sectors wrap around a fifth, with no whole-sector BSP separator.
    # Every candidate partition must split at least one source sector.
    return polygons([
        [(0,0),(0,384),(128,384),(128,256),(128,0)],
        [(128,256),(128,384),(512,384),(512,256),(384,256)],
        [(384,-128),(384,0),(384,256),(512,256),(512,-128)],
        [(0,-128),(0,0),(128,0),(384,0),(384,-128)],
        [(128,0),(128,256),(384,256),(384,0)],
    ],start=(64,128))
