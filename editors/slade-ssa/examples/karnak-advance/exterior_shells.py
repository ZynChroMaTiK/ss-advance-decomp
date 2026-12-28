"""Exterior-facing sector shells for TFE rooms with no surrounding ground.

SSA's inward-facing room walls do not provide TFE's portal visibility rejection.
Add narrow, ordinary sky cells in the unused space outside the source footprint,
so the opposite wall face encloses the room when viewed from another courtyard.
Never overlap playable ground, doors or windows, or add stacked render geometry.
"""
import collections
import numpy as np
import shapely
from shapely.geometry import Polygon,box
from shapely.geometry.polygon import orient
from brush_import import polygons


def prepare(b, floor, roofs):
    from create import footprint, parts, SCALE
    groups=collections.defaultdict(lambda:dict(floors=[],roofs=[]))
    for e,s,p,r,o in polygons(b.world):
        # The open Ra colonnade and switch shrines must never receive an envelope.
        if e['id'] in (99,3893,3931):continue
        if p['flags']&(1<<22) or not p['textures'][0]:continue
        n=np.asarray(p['plane'][:3])@r.T
        if abs(n[1])<.999:continue
        vs=np.asarray(p['vertices'])@r.T+o
        if not len(vs) or np.ptp(vs[:,1])>.01:continue
        h=float(vs[:,1].mean())
        if not (-3.2<=h<=100):continue
        q=dict(p,triangles=[(np.asarray(t)@r.T+o).tolist() for t in p['triangles']])
        g=footprint(q)
        if g.is_empty:continue
        group=groups[e['id'],id(s)]
        if n[1]>.999 and h<=4.1:group['floors'].append((g,round(h*SCALE)))
        elif n[1]<-.999:group['roofs'].append(g)
    shells=[];outlines=collections.defaultdict(list)
    reserved=floor.buffer(.05,join_style=2)
    reserved=shapely.union_all([reserved]+[box(*d['closure_bounds']).buffer(.05,join_style=2) for d in b.door_frames],grid_size=.05)
    for group in groups.values():
        if not group['floors'] or not group['roofs']:continue
        cover=shapely.union_all(group['roofs'],grid_size=.05)
        for g in parts(shapely.union_all([g for g,h in group['floors']],grid_size=.05)):
            # Only fully roofed rooms justify a closed outer envelope. Partial
            # roof coverage includes colonnades/windows and must stay open.
            if g.area<400 or cover.intersection(g).area<g.area*.999:continue
            shape=Polygon(g.exterior).convex_hull
            if shape.intersection(floor).area<shape.area*.8:continue
            base=min(0,min(h for f,h in group['floors'] if f.intersects(g)))
            height=max((h for f,h in roofs if f.intersection(g).area>1),default=base+128)+80
            outlines[base,height].append(shape)
    for (base,height),shapes in outlines.items():
        for shape in parts(shapely.union_all(shapes,grid_size=.05)):
            ring=shape.buffer(.5,join_style=2).difference(shape.buffer(.05,join_style=2)).difference(reserved)
            # Clipping against all original ground preserves every authored
            # entrance, window opening and adapted door approach.
            ring=shapely.set_precision(ring,.05)
            ring=shapely.union_all([p for p in parts(ring) if p.area>=1],grid_size=.05)
            if ring.is_empty:continue
            shells.append(dict(shape=ring,floor=base,height=height,footprint=list(shape.bounds)))
            reserved=shapely.union_all([reserved,ring],grid_size=.05)
    b.exterior_shells=shells
    print('exterior shells',len(shells),[(s['footprint'],s['height']) for s in shells],flush=True)


def install(b):
    """Append shells after the original ground conversion, preserving that work."""
    from create import parts,project
    from brush_cells import compact_parts
    cells=[]
    b.cell_shells=[False]*len(b.cells);b.cell_shell_heights=[0]*len(b.cells)
    for shell in b.exterior_shells:
        for p in parts(shell['shape']):
            for c in compact_parts(p):
                points=[project(x,y) for x,y in orient(c,sign=-1).exterior.coords[:-1]]
                poly=Polygon(points)
                if not poly.is_valid or poly.area<=0:continue
                cells.append(('outside',[(round(x),round(y)) for x,y in orient(poly,sign=-1).exterior.coords[:-1]]))
                b.cell_roofs.append(0);b.cell_gates.append(-1);b.cell_heights.append(shell['floor'])
                b.cell_ground.append('Textures/Test/BetterQuality/SandWS05.tex')
                b.cell_skies.append(4096);b.cell_shells.append(True);b.cell_shell_heights.append(shell['height'])
    vertices={p for _,poly in cells for p in poly}
    for kind,poly in cells:
        out=[]
        for a,z in zip(poly,poly[1:]+poly[:1]):
            dx,dy=z[0]-a[0],z[1]-a[1]
            mids=[p for p in vertices if p!=z and (p[0]-a[0])*dy==(p[1]-a[1])*dx and min(a[0],z[0])<=p[0]<=max(a[0],z[0]) and min(a[1],z[1])<=p[1]<=max(a[1],z[1])]
            out+=sorted(mids,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        b.cells.append((kind,out))
