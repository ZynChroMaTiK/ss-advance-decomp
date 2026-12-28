"""Read transformed source brush faces for offline SSA sector conversion.

This does not emit runtime triangle geometry or extend the sector renderer.
"""
import numpy as np
from source_geometry import prop

def polygons(world):
    by_brush={}
    for sector in world['sectors']:by_brush.setdefault(sector['brush'],[]).append(sector)
    for entity in world['entities']:
        static_mover='MovingBrush.ecl' in entity['kind'] and prop(entity,101,3,-1)==-1
        if ('WorldBase.ecl' not in entity['kind'] and not static_mover) or 'brush' not in entity or prop(entity,100,4,0):continue
        rotation=np.asarray(entity['rotation']).reshape(3,3);origin=np.asarray(entity['placement'][:3])
        for sector in by_brush.get(entity['brush'],[]):
            for polygon in sector['polygons']:
                if polygon['flags']&(1<<17):continue
                yield entity,sector,polygon,rotation,origin
