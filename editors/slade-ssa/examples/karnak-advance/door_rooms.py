"""Adapt paired TFE sliding leaves to sealed rectangular SSA door volumes."""
import shapely
from shapely.geometry import Point,LineString,box


def simplify(b,floor,floors):
    b.door_frames=[];b.door_rooms=[];b.door_roofs=[];jambs=[];thresholds=[]
    for d in b.source_doors:
        if d['kind']!='door' or d['initial_open']:continue
        x,y,X,Y=d['shape'].bounds;cx,cy=(x+X)/2,(y+Y)/2;horizontal=X-x>Y-y
        axis=LineString([(cx-2000,cy),(cx+2000,cy)] if horizontal else [(cx,cy-2000),(cx,cy+2000)])
        section=floor.intersection(axis)
        pieces=[section] if section.geom_type=='LineString' else list(getattr(section,'geoms',[]))
        pieces=[p for p in pieces if p.geom_type=='LineString' and p.distance(Point(cx,cy))<.1]
        if not pieces:raise ValueError(f'Door {d["ids"]} has no containing passage')
        passage=max(pieces,key=lambda p:p.length);a,c,A,C=passage.bounds
        # Close the full cross-passage, retaining a single rectangular aperture.
        shape=box(x,cy-.8,X,cy+.8) if horizontal else box(cx-.8,y,cx+.8,Y)
        closure=box(a,cy-.8,A,cy+.8) if horizontal else box(cx-.8,c,cx+.8,C)
        shape=shapely.set_precision(shape,.05);closure=shapely.set_precision(closure,.05)
        base=round(d['bottom']*40/16)*16;top=base+max(224,round((d['top']-d['bottom'])*40/16)*16)
        d.update(shape=shape,frame=shape,closure_bounds=list(closure.bounds),horizontal=horizontal,
            bottom=base/40,top=top/40,panel_width=round((X-x if horizontal else Y-y)*40),panel_height=top-base)
        jambs.append(closure.difference(shape));thresholds.append(shape);b.door_frames.append(d)
        # Cover the whole masonry surround, not only the narrow walking lane.
        # This is a bounded portico; the courtyard beyond it remains outdoors.
        canopy=box(a,cy-4.8,A,cy+4.8) if horizontal else box(cx-4.8,c,cx+4.8,C)
        b.door_roofs.append(dict(shape=shapely.set_precision(canopy,.05),ceiling=top+32,ids=d['ids']))
        for sign in (-1,1):
            for band in (0,1):
                near=.8+band*2;far=near+2;p0,p1=sorted((sign*near,sign*far))
                room=box(x,cy+p0,X,cy+p1) if horizontal else box(cx+p0,y,cx+p1,Y)
                end=Point(cx,cy+sign*(far+.1)) if horizontal else Point(cx+sign*(far+.1),cy)
                outside=max((h for g,h,_ in floors if g.buffer(.05).covers(end)),default=base)
                if outside<-128:outside=0
                target=base if band==0 else round((base+outside)/32)*16
                b.door_rooms.append(dict(shape=shapely.set_precision(room,.05),floor=target,ceiling=max(top+32,target+224)))
    # The paired source leaves can sit at a clipped ground-brush boundary.
    # Keep the whole adapted passage, including radius clearance at both ends.
    result=shapely.union_all([floor]+thresholds+[r['shape'] for r in b.door_rooms],grid_size=.05)
    return result.difference(shapely.union_all(jambs,grid_size=.05))
