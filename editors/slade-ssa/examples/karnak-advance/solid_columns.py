"""Source column volumes reduced to bounded, flat-topped SSA sectors.

WLD polygon vertex tables are unordered. Use triangle geometry/convex footprints,
never connect that table as if it were an edge loop.
"""
import numpy as np
import shapely
from shapely.geometry import MultiPoint
from source_geometry import prop,transformed


def prepare(b,floor):
    volumes=[]
    for e in b.world['entities']:
        name=prop(e,100,1,'').lower()
        if 'WorldBase.ecl' not in e['kind'] or 'brush' not in e or prop(e,100,2,0):continue
        if not any(n in name for n in ('column','collumn','pillar','obelisk')):continue
        faces=list(transformed(b.world,e));vs=np.asarray([v for f in faces for v in f['vertices']])
        if not len(vs):continue
        lo=vs.min(0);hi=vs.max(0);center=(lo+hi)/2
        if not (-550<=center[0]<=1030 and 1790<=center[2]<=2670):continue
        shape=MultiPoint(vs[:,[0,2]]).convex_hull
        if shape.is_empty or shape.area>2000 or floor.distance(shape)>.1:continue
        # Four straight sides retain the source position, dimensions and heading
        # within the existing map line budget. Upper tiers merge by footprint.
        shape=shapely.set_precision(shape.minimum_rotated_rectangle,.05)
        candidates=[f for f in faces if f['textures'][0] and abs(f['plane'][1])<.01]
        texture=next((f['textures'][0] for f in candidates if 'collumn' in f['textures'][0].lower()),candidates[0]['textures'][0] if candidates else 'Textures/Levels/KarnakAproaching/BaseWall01_256.tex')
        match=next((v for v in volumes if v['shape'].symmetric_difference(shape).area<.1),None)
        if match:match['top']=max(match['top'],round(hi[1]*40));match['entities'].append(e['id'])
        else:volumes.append(dict(shape=shape,top=round(hi[1]*40),texture=texture,entities=[e['id']]))
    for v in volumes:v['source_top']=v['top'];v['top']=min(2048,v['top'])
    b.solid_columns=volumes;b.columns=[(v['shape'].centroid.x,v['shape'].centroid.y) for v in volumes]
    assert len(volumes)>=50,('Missing source columns',len(volumes))
    return volumes
