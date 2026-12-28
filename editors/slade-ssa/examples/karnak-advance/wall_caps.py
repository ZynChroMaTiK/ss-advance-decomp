"""Ordinary solid wall-top sectors, derived offline from flat TFE roof faces.

Only closed voids with complete original opaque roof coverage are filled. This
gives exterior walls a physical floor top below the shared sky, like columns;
it cannot roof a courtyard, occupy playable ground or invent stacked geometry.
"""
import numpy as np
import shapely
from shapely.geometry import Polygon
from shapely.geometry.polygon import orient
from brush_import import polygons


def install(b):
    from create import parts,footprint
    from brush_cells import compact_parts
    occupied=shapely.union_all([Polygon(p) for _,p in b.cells])
    holes=[Polygon(h) for p in parts(occupied) for h in p.interiors]
    roofs=[]
    for e,s,p,r,o in polygons(b.world):
        if not p['textures'][0] or p['flags']&((1<<22)|(1<<17)):continue
        normal=np.asarray(p['plane'][:3])@r.T
        if normal[1]<.999:continue
        vs=np.asarray(p['vertices'])@r.T+o
        if not len(vs) or np.ptp(vs[:,1])>.01:continue
        height=round(float(vs[:,1].mean())*40)
        if height<128 or height>2048:continue
        q=dict(p,triangles=[(np.asarray(t)@r.T+o).tolist() for t in p['triangles']])
        shape=footprint(q)
        if shape.is_empty:continue
        shape=shapely.transform(shape,lambda xy:(xy-np.array([240,2230]))*40)
        roofs.append((shape,height,p['textures'][0]))
    b.wall_caps=[];b.wall_cap_omitted=[]
    for hole in holes:
        choices=[(height,name) for shape,height,name in roofs if hole.difference(shape.buffer(.1)).area<.01]
        if not choices:
            b.wall_cap_omitted.append(dict(bounds=list(hole.bounds),reason='No complete flat opaque source roof'));continue
        height,name=max(choices)
        # Do not fill an existing open courtyard with its surrounding cornice.
        assert any(h==height and hole.difference(g.buffer(.1)).area<.01 for g,h,n in roofs)
        for poly in compact_parts(hole):
            points=[(round(x),round(y)) for x,y in orient(poly,sign=-1).exterior.coords[:-1]]
            sector=len(b.cells);b.cells.append(('outside',points))
            b.cell_heights.append(height);b.cell_roofs.append(0);b.cell_gates.append(-1)
            b.cell_ground.append(name);b.cell_skies.append(max(1120,height+128))
            b.cell_shells.append(False);b.cell_shell_heights.append(0)
            b.wall_caps.append(dict(sector=sector,height=height,source=name,polygon=points))
    # Align original boundary subdivisions with each new wall-top polygon.
    vertices={p for _,poly in b.cells for p in poly};split=[]
    for kind,poly in b.cells:
        out=[]
        for a,z in zip(poly,poly[1:]+poly[:1]):
            dx,dy=z[0]-a[0],z[1]-a[1]
            mids=[p for p in vertices if p!=z and (p[0]-a[0])*dy==(p[1]-a[1])*dx and min(a[0],z[0])<=p[0]<=max(a[0],z[0]) and min(a[1],z[1])<=p[1]<=max(a[1],z[1])]
            out+=sorted(mids,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        split.append((kind,out))
    b.cells=split
