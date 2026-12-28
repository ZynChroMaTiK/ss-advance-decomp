"""Collision cells rebuilt from original floor faces, without outline smoothing."""
import collections,math
import numpy as np
import shapely
from shapely.geometry import Polygon,Point,LineString,box
from shapely.ops import polygonize
from shapely.geometry.polygon import orient
from brush_import import polygons
from source_geometry import prop,doors

def compact_parts(p):
    """Try bounded merge orders without discarding any source boundary."""
    from geometry import convex_parts
    best=convex_parts(p)
    if len(best)<4:return best
    for mode in (0,1):
        pieces=list(shapely.constrained_delaunay_triangles(p).geoms)
        while True:
            edges=collections.defaultdict(list)
            for i,g in enumerate(pieces):
                points=list(g.exterior.coords)
                for a,z in zip(points,points[1:]):edges[tuple(sorted((a,z)))].append(i)
            candidates=[]
            for (a,z),owners in edges.items():
                if len(owners)!=2:continue
                i,j=owners;hull=shapely.union(pieces[i],pieces[j]).convex_hull
                if abs(hull.area-pieces[i].area-pieces[j].area)>1e-7:continue
                score=hull.area if mode else -math.dist(a,z)
                candidates.append((score,-len(hull.exterior.coords),i,j,hull))
            if not candidates:break
            _,_,i,j,hull=max(candidates,key=lambda c:c[:4]);pieces[i]=hull;pieces.pop(j)
        def cost(ps):return sum(len(g.exterior.coords)-1 for g in ps)
        if cost(pieces)<cost(best):best=pieces
    return best

def rebuild(b):
    from create import footprint,parts,project,SCALE
    floors=[];roofs=[];waters=[]
    for e,s,p,rotation,origin in polygons(b.world):
        normal=np.asarray(p['plane'][:3])@rotation.T
        vs=np.asarray(p['vertices'])@rotation.T+origin
        if not len(vs):continue
        # Small-temple ramp/cheek slopes are deliberately omitted. Their route
        # is replaced by simple flat entry steps in small_temples.prepare.
        if e['id'] in (3893,3931) and .001<abs(normal[1])<.999:continue
        if vs[:,0].min()<-550 or vs[:,0].max()>1030 or vs[:,2].min()<1696 or vs[:,2].max()>2670:continue
        if abs(normal[1])<.5:continue
        q=dict(p,triangles=[(np.asarray(t)@rotation.T+origin).tolist() for t in p['triangles']])
        g=footprint(q)
        if g.is_empty or g.area<.01:continue
        h=float(vs[:,1].mean());name=next((n for n in p['textures'] if n),'')
        wet='waterfx.tex' in name.lower() and -24<=h<=4.1
        if wet:waters.append((g,h));continue
        if p['flags']&(1<<22) and not wet:continue
        if normal[1]>.5 and -24<=h<=(8.01 if e['id']==99 else 4.1) and name:
            if np.ptp(vs[:,1])>.01:
                # Source slopes become flat 48-unit stairs. Both rendering and
                # collision use these same ordinary horizontal sector floors.
                for tri in q['triangles']:
                    low=math.floor(min(v[1]*SCALE for v in tri)/48)*48
                    high=math.ceil(max(v[1]*SCALE for v in tri)/48)*48
                    for level in range(low,high,48):
                        cut=tri
                        for threshold,sign in ((level/SCALE,1),((level+48)/SCALE,-1)):
                            result=[]
                            for a,z in zip(cut,cut[1:]+cut[:1]):
                                da=(a[1]-threshold)*sign;dz=(z[1]-threshold)*sign
                                if da>=0:result.append(a)
                                if (da>=0)!=(dz>=0):
                                    t=da/(da-dz);result.append([a[i]+(z[i]-a[i])*t for i in range(3)])
                            cut=result
                            if len(cut)<3:break
                        if len(cut)>=3:
                            part=Polygon([(v[0],v[2]) for v in cut])
                            if part.area>.001:floors.append((part,level+48,name))
            else:floors.append((g,round(h*SCALE),name))
        if normal[1]<-.999 and np.ptp(vs[:,1])<.01 and 4<=h<=100 and name:roofs.append((g,round(h*SCALE)))
    floor=shapely.union_all([g for g,_,_ in floors]+[g for g,_ in waters],grid_size=.05)
    b.source_doors=doors(b.world,floor.buffer(.1),clip=False)
    for d in b.source_doors:d['shape']=shapely.set_precision(d['shape'],.05)
    from door_rooms import simplify
    floor=simplify(b,floor,floors)
    from small_temples import prepare,room_at,sky_height
    floor=prepare(b,floor)
    from solid_columns import prepare as columns
    columns(b,floor)
    # Columns are explicit raised solid sectors, included in the planar partition.
    # Keep their ground footprint out of actor placement and walking routes.
    column_union=shapely.union_all([v['shape'] for v in b.solid_columns],grid_size=.05)
    floor=shapely.union_all([floor,column_union],grid_size=.05)
    # Retain genuine disconnected decorative islands, but omit unreachable rooms.
    start=Point(b.start['placement'][0],b.start['placement'][2]);parts_floor=parts(floor)
    if not parts_floor:raise ValueError('No source walkable floors')
    floor=min(parts_floor,key=lambda p:p.distance(start))
    from exterior_shells import prepare as enclose
    enclose(b,floor,roofs)
    wet=shapely.union_all([g for g,_ in waters],grid_size=.05).intersection(floor)
    shallow=[]
    for pool in parts(wet):
        banks=collections.defaultdict(float)
        for g,h,_ in floors:
            if -40<=h<=160:banks[h]+=pool.boundary.intersection(g.buffer(.05)).length
        bank=max(banks,key=banks.get) if banks else 0
        nearby=[h for h,length in banks.items() if length>max(banks.values(),default=0)*.1]
        shallow.append((pool,max(bank-16,max(nearby,default=bank)-48)))
    boundaries=[floor.boundary,wet.boundary]
    boundaries.extend(v['shape'].boundary for v in b.solid_columns)
    boundaries.extend(g.intersection(floor).boundary for g,_,_ in floors)
    boundaries.extend(g.intersection(floor).boundary for g,_ in roofs)
    boundaries.extend(d['shape'].boundary for d in b.source_doors if not d['initial_open'])
    boundaries.extend(r['shape'].boundary for r in b.door_rooms)
    boundaries.extend(r['shape'].intersection(floor).boundary for r in b.door_roofs)
    boundaries.extend(r['shape'].boundary for r in b.shrine_rooms)
    boundaries.extend(r['region'].boundary for r in b.shrines)
    boundaries.append(box(544,1790,688,1888).intersection(floor).boundary)
    grouped=collections.defaultdict(list)
    from create import rgb
    ground_ids={};ground_names={}
    for _,_,name in floors:
        if name in ground_names:continue
        average=b.resources.image(name).resize((1,1)).getpixel((0,0))
        color=min(range(1,255),key=lambda i:sum((a-z)**2 for a,z in zip(rgb(b.palette[i]),average)))
        ground_names[name]=ground_ids.setdefault(color,name)
    for p in polygonize(shapely.union_all(boundaries,grid_size=.05)):
        if p.area<.001:continue
        q=p.representative_point()
        if not floor.covers(q):continue
        candidates=[(h,n) for g,h,n in floors if g.covers(q)]
        height,ground=max(candidates,default=(0,'Textures/Test/BetterQuality/SandWS05.tex'))
        ground=ground_names.get(ground,ground)
        # Sub-texel source ledges share an sixteen-unit flat step band.
        height=round(height/16)*16
        # Deep swimming/trap subspaces cannot coexist with the upper route in
        # SSA's single floor per XY cell. Keep their footprint as a shallow court.
        if height<-128:height=0
        water=wet.covers(q)
        if water:
            height=next((h for g,h in shallow if g.covers(q)),-16)
        ceiling=min((h for g,h in roofs if h>=height+128 and g.covers(q)),default=0)
        # Flat source soffits retain their original height. Only floors/slopes
        # use stair bands; doorway and shrine adapters still override locally.
        ceiling=round(ceiling)
        room=next((r for r in b.door_rooms if r['shape'].covers(q)),None)
        if room:
            height=room['floor'];ceiling=max(ceiling,room['ceiling']);water=False
            ground='Textures/Test/BetterQuality/FloorWS08.tex'
        shrine=room_at(b,q)
        if shrine:
            height=shrine['floor'];ceiling=shrine['ceiling'];water=False
            ground='Textures/Test/BetterQuality/FloorWS08.tex'
        if not ceiling:
            cover=next((r for r in b.door_roofs if r['shape'].covers(q)),None)
            if cover:ceiling=max(height+128,cover['ceiling'])
        gate=next((i for i,d in enumerate(b.source_doors) if not d['initial_open'] and d['shape'].covers(q)),-1)
        if gate>=0:
            d=b.source_doors[gate];height=round(d['bottom']*SCALE);water=False
            ground='Textures/Test/BetterQuality/FloorWS08.tex'
            if d['kind']=='door':ceiling=round(d['top']*SCALE)
        column=next((v for v in b.solid_columns if v['shape'].covers(q)),None)
        if column:height=column['top'];ceiling=0;water=False;gate=-1;ground='Textures/Test/BetterQuality/SandWS05.tex'
        sky=(max(height+128,sky_height(b,q,1120)) if not column else 4096) if not ceiling else 0
        ground=ground_names.get(ground,ground_names.get(ground.replace('/',chr(92)),ground))
        grouped[('water' if water else 'inside' if ceiling else 'outside',height,ceiling,gate,ground,sky)].append(p)
    cells=[];b.cell_roofs=[];b.cell_gates=[];b.cell_heights=[];b.cell_ground=[];b.cell_skies=[]
    for (kind,height,ceiling,gate,ground,sky),polys in grouped.items():
        for p in parts(shapely.union_all(polys,grid_size=.05)):
            # Keep triangulation/merging diagonals away from the exact original
            # player marker. Its admission clearance applies to cell boundaries,
            # even when those boundaries are unobstructed internal portals.
            marker_cell=box(start.x-1.6,start.y-1.6,start.x+1.6,start.y+1.6)
            regions=parts(p.difference(marker_cell))+[marker_cell] if p.covers(marker_cell) else [p]
            for c in [c for region in regions for c in compact_parts(region)]:
                points=[project(x,y) for x,y in orient(c,sign=-1).exterior.coords[:-1]]
                # Share the two-unit world-texel grid across all boundaries.
                poly=Polygon(points)
                if not poly.is_valid or poly.area<=0:continue
                points=list(orient(poly,sign=-1).exterior.coords)[:-1]
                points=[(round(x),round(y)) for x,y in points]
                cells.append((kind,points));b.cell_roofs.append(ceiling);b.cell_gates.append(gate);b.cell_heights.append(height);b.cell_ground.append(ground);b.cell_skies.append(sky)
    vertices=set(p for _,poly in cells for p in poly);split=[]
    for kind,poly in cells:
        out=[]
        for a,z in zip(poly,poly[1:]+poly[:1]):
            dx,dy=z[0]-a[0],z[1]-a[1]
            mids=[p for p in vertices if p!=z and (p[0]-a[0])*dy==(p[1]-a[1])*dx and min(a[0],z[0])<=p[0]<=max(a[0],z[0]) and min(a[1],z[1])<=p[1]<=max(a[1],z[1])]
            out+=sorted(mids,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        split.append((kind,out))
    b.cells=split;b.floor=floor.difference(column_union);b.floor_sources=[(g,h/SCALE,0,n) for g,h,n in floors]
    b.roof_regions=[(h,g) for g,h in roofs];b.door_steps=[]
    from exterior_shells import install
    install(b)
    print('source brush cells',len(cells),'vertices',len(vertices),'floor area',floor.area,flush=True)
