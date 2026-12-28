"""Decompose Doom boundaries into convex SSA authoring cells, retaining holes."""
from collections import defaultdict
import shapely
from shapely.geometry import LineString,Polygon
from shapely.ops import polygonize,unary_union,split

def winding(edges,p):
    x,y=p;number=0
    for a,b in edges:
        cross=(b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0])
        if a[1]<=y<b[1] and cross>0:number+=1
        elif b[1]<=y<a[1] and cross<0:number-=1
    return number

def convex_parts(polygon):
    if abs(polygon.area-polygon.convex_hull.area)<1e-7:return [polygon.convex_hull]
    pieces=list(shapely.constrained_delaunay_triangles(polygon).geoms)
    while True:
        edges=defaultdict(list)
        for i,p in enumerate(pieces):
            points=list(p.exterior.coords)
            for a,b in zip(points,points[1:]):edges[tuple(sorted((a,b)))].append(i)
        candidates=[]
        for (a,b),owners in edges.items():
            if len(owners)!=2:continue
            i,j=owners;hull=shapely.union(pieces[i],pieces[j]).convex_hull
            if abs(hull.area-pieces[i].area-pieces[j].area)<1e-7:
                candidates.append(((a[0]-b[0])**2+(a[1]-b[1])**2,i,j,hull))
        if not candidates:break
        _,i,j,hull=max(candidates,key=lambda v:(v[0],-v[1],-v[2]))
        pieces[i]=hull;pieces.pop(j)
    return pieces

def cells(data):
    boundaries=defaultdict(list);fences=defaultdict(list);vertices=data['vertexes'];sides=data['sidedefs']
    for a,b,flags,special,tag,front,back in data['linedefs']:
        if back!=65535 and sides[front][-1]==sides[back][-1]:
            if any(sides[s][4].rstrip(b'\0')!=b'-' for s in (front,back)):
                fences[sides[front][-1]].append((vertices[a],vertices[b]))
            continue
        for side,v,w in ((front,a,b),(back,b,a)):
            if side!=65535:boundaries[sides[side][-1]].append((vertices[v],vertices[w]))
    result=[]
    for sector,edges in sorted(boundaries.items()):
        polygons=list(polygonize(unary_union([LineString(edge) for edge in edges])))
        for polygon in polygons:
            if not winding(edges,polygon.representative_point().coords[0]):continue
            pieces=convex_parts(polygon)
            for a,b in fences[sector]:
                dx,dy=b[0]-a[0],b[1]-a[1]
                cutter=LineString([(a[0]-dx*10000,a[1]-dy*10000),(b[0]+dx*10000,b[1]+dy*10000)])
                pieces=[q for p in pieces for q in split(p,cutter).geoms]
            for part in pieces:
                part=shapely.geometry.polygon.orient(part,sign=-1)
                points=[(round(x),round(y)) for x,y in list(part.exterior.coords)[:-1]]
                assert Polygon(points).equals(part),'decomposition introduced a noninteger vertex'
                result.append((sector,points))
    return result
