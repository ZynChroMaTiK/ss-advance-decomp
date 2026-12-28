"""Source brush footprints, ceiling planes and paired Karnak doors.

Moving brushes store local vertices. Apply the saved entity rotation/translation
before projecting them; treating their placement marker as a whole room is wrong.
"""
import math
from shapely.geometry import Polygon,Point,MultiPoint
from shapely.ops import unary_union
import shapely

def project(x,z):return (round((x-240)*40),round((z-2230)*40))

def prop(e,cls,index,default=None):
    p=e.get('properties',{});return p.get(cls*256+index,p.get(str(cls*256+index),default))

def transformed(world,e):
    rotation=e['rotation'];origin=e['placement'][:3]
    for s in world['sectors']:
        if s['brush']!=e.get('brush'):continue
        for p in s['polygons']:
            q=dict(p)
            q['vertices']=[tuple(sum(rotation[i*3+j]*v[j] for j in range(3))+origin[i] for i in range(3)) for v in p['vertices']]
            yield q

def brush_shape(world,e):
    return MultiPoint([(v[0],v[2]) for p in transformed(world,e) for v in p['vertices']]).convex_hull


def rear_entrance(world):
    """Recover the separated auto-start entrance leaves at their closed marks.

    Property101/4 is Auto start, not an open-state bit. These two saved leaf
    footprints do not touch, so the ordinary paired-wing search misses them.
    Their next MovingBrushMarker positions bring them together behind the start.
    """
    from shapely.affinity import translate
    es={e['id']:e for e in world['entities']};shapes=[];vertices=[]
    for identity in (139,352):
        e=es[identity];marker=es[prop(e,101,3)];closed=es[prop(marker,202,2)]
        dx=closed['placement'][0]-e['placement'][0];dz=closed['placement'][2]-e['placement'][2]
        shapes.append(translate(brush_shape(world,e),xoff=dx,yoff=dz))
        vertices.extend(v for p in transformed(world,e) for v in p['vertices'])
    shape=shapely.set_precision(unary_union(shapes).convex_hull,.05)
    assert shape.bounds==(806.6,2044.25,807.4,2051.75),shape.bounds
    return dict(ids=[139,352],kind='door',shape=shape,top=max(v[1] for v in vertices),
        bottom=min(v[1] for v in vertices),texture='Textures/Levels/Oasis/Block01.tex',initial_open=False,rear_entrance=True)

def doors(world,floor,clip=True):
    wings=[]
    for e in world['entities']:
        if 'MovingBrush.ecl' not in e['kind'] or 'door wing' not in prop(e,101,1,'').lower():continue
        if not -2<=e['placement'][1]<=4:continue
        shape=brush_shape(world,e)
        if not shape.intersects(floor):continue
        wings.append((e,shape))
    paired=[];used=set()
    for e,shape in wings:
        if e['id'] in used:continue
        peers=[(f,g) for f,g in wings if f['id']!=e['id'] and f['id'] not in used
               and abs(f['placement'][3]-e['placement'][3])<.1 and g.distance(shape)<.1]
        if not peers:continue
        f,g=min(peers,key=lambda p:p[1].centroid.distance(shape.centroid))
        used.update((e['id'],f['id']));whole=unary_union([shape,g]).convex_hull
        # Keep thin gate slabs, rather than turning the containing room into a door.
        whole=shapely.set_precision(whole,.25 if clip else .025)
        if clip:whole=whole.intersection(floor)
        if whole.is_empty or whole.geom_type!='Polygon':continue
        vertices=[v for wing in (e,f) for p in transformed(world,wing) for v in p['vertices']]
        faces=[p for wing in (e,f) for p in transformed(world,wing) if p['textures'][0]]
        face=max(faces,key=lambda p:Polygon([(v[0]+v[2],v[1]) for v in p['vertices']]).area)
        paired.append(dict(ids=[e['id'],f['id']],kind='door',shape=whole,top=max(v[1] for v in vertices),
                           bottom=min(v[1] for v in vertices),texture=face['textures'][0],
                           initial_open=bool(prop(e,101,4,0) or prop(f,101,4,0))))
    # Saved entrance leaves are separated at their auto-start positions. Recover
    # their closed marker positions explicitly so the rear gate joins the map.
    paired.append(rear_entrance(world))
    # The two entrance switches lower this original secret platform. Adapt its
    # vertical travel to a reusable SSA lift; it remains separate from the room.
    e=next(e for e in world['entities'] if e['id']==1406)
    shape=shapely.set_precision(brush_shape(world,e),.25).intersection(floor)
    if shape.geom_type=='Polygon' and not shape.is_empty:
        paired.append(dict(ids=[1406],kind='lift',shape=shape,top=17.875,bottom=2.125,
                           texture='Textures/Levels/KarnakEnterComplex/Wall01.tex',initial_open=False))
    return paired

def ceilings(world,floor,footprint):
    groups={}
    for s in world['sectors']:
        if s['brush']!=0:continue
        for p in s['polygons']:
            if p['plane'][1]>-.9 or not p['textures'][0] or p['flags']&(1<<22):continue
            h=sum(v[1] for v in p['vertices'])/len(p['vertices'])
            if not 4<=h<=60:continue
            g=footprint(p).intersection(floor)
            if g.area<.5:continue
            groups.setdefault(round(h*40),[]).append(g)
    result=[];covered=Polygon()
    for h in sorted(groups):
        shape=shapely.set_precision(unary_union(groups[h]),.05).difference(covered)
        if shape.is_empty:continue
        result.append((h,shape));covered=unary_union([covered,shape])
    result.append((0,floor.difference(covered)))
    return result


def frame_doors(items,floor):
    """Fit rectangular moving slabs inside solid, cross-passage masonry frames."""
    from shapely.geometry import box,LineString
    floor=shapely.set_precision(floor,.05)
    jambs=[];frames=[]
    for d in items:
        if d['kind']!='door' or d['initial_open']:continue
        x,y,X,Y=d['shape'].bounds;horizontal=X-x>Y-y
        cx,cy=(x+X)/2,(y+Y)/2
        span=(X-x if horizontal else Y-y)*40
        width=max(128,2**int(math.floor(math.log2(span))))/40
        thickness=max(.5,Y-y if horizontal else X-x)
        probe=LineString([(cx-60,cy),(cx+60,cy)]) if horizontal else LineString([(cx,cy-60),(cx,cy+60)])
        cut=floor.intersection(probe);pieces=[cut] if cut.geom_type=='LineString' else list(cut.geoms)
        cut=min(pieces,key=lambda g:g.distance(Point(cx,cy)))
        a,b,A,B=cut.bounds
        if (A-a if horizontal else B-b)>60:
            a,A=cx-max(width/2+.8,(X-x)/2),cx+max(width/2+.8,(X-x)/2)
            b,B=cy-max(width/2+.8,(Y-y)/2),cy+max(width/2+.8,(Y-y)/2)
        extent=(A-a if horizontal else B-b)
        width=min(width,max(3.2,extent-1.6))
        # Keep exact power-of-two texel dimensions whenever the passage permits.
        width=max(128,2**int(math.floor(math.log2(width*40))))/40
        if horizontal:
            slab=box(cx-width/2,cy-thickness/2,cx+width/2,cy+thickness/2)
            frame=box(a,cy-thickness/2-.8,A,cy+thickness/2+.8)
            clear=box(cx-width/2,frame.bounds[1],cx+width/2,frame.bounds[3])
        else:
            slab=box(cx-thickness/2,cy-width/2,cx+thickness/2,cy+width/2)
            frame=box(cx-thickness/2-.8,b,cx+thickness/2+.8,B)
            clear=box(frame.bounds[0],cy-width/2,frame.bounds[2],cy+width/2)
        # Some original thresholds are raised brush floors omitted by the
        # ground-only footprint. Bridge a bounded gap along the door normal,
        # stopping inside the next authored room, never along the side posts.
        left,bottom,right,top=clear.bounds
        for sign in (-1,1):
            for distance in (.8+i*.25 for i in range(65)):
                px,py=(cx,cy+sign*(thickness/2+distance)) if horizontal else (cx+sign*(thickness/2+distance),cy)
                if floor.covers(Point(px,py)):
                    if horizontal:
                        if sign<0:bottom=min(bottom,py-.8)
                        else:top=max(top,py+.8)
                    else:
                        if sign<0:left=min(left,px-.8)
                        else:right=max(right,px+.8)
                    break
        clear=box(left,bottom,right,top)
        height=max(256,min(1024,2**int(math.floor(math.log2(max(256,(d['top']-d['bottom'])*40))))))
        d.update(shape=shapely.set_precision(slab,.05),frame=shapely.set_precision(clear,.05),panel_width=round(width*40),panel_height=height,closure_bounds=list(frame.bounds),horizontal=horizontal)
        d['top']=(round(d['bottom']*32/16)*16+height)/40
        jambs.append(frame.difference(clear));frames.append(d)
    # Source room floors may stop at the moving brush. Restore the actual
    # threshold beneath the opening before sealing its sides.
    floor=shapely.union_all([floor]+[d['frame'] for d in frames],grid_size=.05)
    return floor.difference(unary_union(jambs)),frames
