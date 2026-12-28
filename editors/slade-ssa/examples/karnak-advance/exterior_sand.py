"""Import the source exterior sand shelf using ordinary bounded flat sectors.

The large WorldBase faces are intentionally outside the playable-floor import.
Clip their actual footprints to the existing coordinate profile, subtract all
admitted architecture, and retain their original eight-metre elevation. Never
replace room floors or invent a ground plane through source courtyard holes.
"""
import numpy as np
import shapely
from shapely.geometry import Polygon,LineString,box
from shapely.geometry.polygon import orient
from brush_import import polygons


def install(b):
    from create import footprint,parts
    from brush_cells import compact_parts
    planes=[];faces=0
    for e,s,p,r,o in polygons(b.world):
        if e['id'] not in (1,99) or 'sandws05' not in p['textures'][0].lower():continue
        vs=np.asarray(p['vertices'])@r.T+o;n=np.asarray(p['plane'][:3])@r.T
        if n[1]<.999 or np.ptp(vs[:,1])>.01 or abs(vs[:,1].mean()-8)>.01:continue
        q=dict(p,triangles=[(np.asarray(t)@r.T+o).tolist() for t in p['triangles']])
        shape=footprint(q)
        planes.append(shapely.transform(shape,lambda xy:(xy-np.array([240,2230]))*40));faces+=1
    assert planes,'Missing original exterior sand shelf'
    occupied=shapely.union_all([Polygon(p) for _,p in b.cells])
    clip=box(-31968,-24576,31968,24576)
    source=shapely.union_all(planes).intersection(clip)
    sand=shapely.set_precision(source.difference(occupied),1)
    # Every exposed shelf edge needs its own low boundary sector: otherwise
    # a one-sided wall would extend to the common sky and hide distant buildings.
    exposed=sand.boundary.difference(occupied.buffer(.1))
    rim=shapely.set_precision(sand.intersection(exposed.buffer(32,cap_style=2,join_style=2)),1)
    from wall_mapping import Walls
    walls=Walls(b)
    b.exterior_sand=[]
    # A low distant rim terminates the bounded map without a wall extending to
    # the shared sky. It is outside the original playable footprint. Coarse cuts
    # keep every line vector below32768, including the clipped outer boundary.
    axes=(-31968,-16384,0,16384,31968)
    for outer,region in ((False,sand.difference(rim)),(True,rim)):
        for x,X in zip(axes,axes[1:]):
            for y,Y in zip(axes,axes[1:]):
                for piece in parts(region.intersection(box(x,y,X,Y))):
                    if piece.is_empty or piece.area<1:continue
                    for poly in compact_parts(piece):
                        points=[(round(a),round(z)) for a,z in orient(poly,sign=-1).exterior.coords[:-1]]
                        ceiling=2176
                        if outer:
                            tops=[]
                            for a,z in zip(points,points[1:]+points[:1]):
                                edge=LineString([a,z])
                                if edge.intersection(exposed.buffer(.2)).length<edge.length*.99:continue
                                if edge.distance(clip.boundary)<.1:tops.append(448);continue
                                tops.append(walls.top(tuple(v/40+d for v,d in zip(a,(240,2230))),tuple(v/40+d for v,d in zip(z,(240,2230))),320))
                            ceiling=max(448,min(4416,max(tops,default=448)))
                        sector=len(b.cells);b.cells.append(('outside',points))
                        b.cell_heights.append(320);b.cell_roofs.append(0);b.cell_gates.append(-1)
                        b.cell_ground.append('Textures/Test/BetterQuality/SandWS05.tex')
                        b.cell_skies.append(ceiling)
                        b.cell_shells.append(False);b.cell_shell_heights.append(0)
                        b.exterior_sand.append(dict(sector=sector,outer_rim=outer,sky_height=ceiling,polygon=points))
    vertices={p for _,poly in b.cells for p in poly};split=[]
    for kind,poly in b.cells:
        out=[]
        for a,z in zip(poly,poly[1:]+poly[:1]):
            dx,dy=z[0]-a[0],z[1]-a[1]
            mids=[p for p in vertices if p!=z and (p[0]-a[0])*dy==(p[1]-a[1])*dx and min(a[0],z[0])<=p[0]<=max(a[0],z[0]) and min(a[1],z[1])<=p[1]<=max(a[1],z[1])]
            out+=sorted(mids,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        split.append((kind,out))
    b.cells=split
    b.exterior_sand_report=dict(source_entities=[1,99],source_faces=faces,height=320,
        coordinate_clip=list(clip.bounds),area=sand.area,sectors=b.exterior_sand)
