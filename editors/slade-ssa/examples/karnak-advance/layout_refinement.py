"""Offline sector-only sky regions and small independent stone switches."""
import collections
import shapely
from shapely.geometry import Point,Polygon,LineString,box
from shapely.geometry.polygon import orient
from shapely.ops import nearest_points
from source_geometry import project


def switch_blocks(b):
    from brush_cells import compact_parts
    from source_events import kind
    edges=collections.defaultdict(list)
    for i,(_,poly) in enumerate(b.cells):
        for a,z in zip(poly,poly[1:]+poly[:1]):edges[tuple(sorted((a,z)))].append((i,a,z))
    original_walls=shapely.union_all([LineString([a,z]) for owners in edges.values() if len(owners)==1 for _,a,z in owners]).buffer(.01)
    moving={i for i,g in enumerate(b.cell_gates) if g>=0}|{v['sector'] for v in b.wall_caps}
    fields=('cell_roofs','cell_gates','cell_heights','cell_ground','cell_skies','cell_shells','cell_shell_heights')
    b.switch_blocks=[]
    entities=[e for e in b.world['entities'] if kind(e)=='Switch' and -2<=e['placement'][1]<=12
              and b.floor.buffer(20).covers(Point(e['placement'][0],e['placement'][2]))]
    for e in sorted(entities,key=lambda e:e['id']):
        if e['id'] in (1602,1603):continue
        q=Point(project(e['placement'][0],e['placement'][2]));choices=[]
        for owners in edges.values():
            for si,a,z in owners:
                if si in moving or b.cell_shells[si]:continue
                if len(owners)>1:
                    if e['id'] not in (1602,1603):continue
                    other=next(i for i,_,_ in owners if i!=si)
                    if b.cell_heights[other]-b.cell_heights[si]<64:continue
                line=LineString([a,z])
                if len(owners)==1 and not original_walls.covers(line):continue
                if line.length<80:continue
                poly=Polygon(b.cells[si][1]);safe=poly.buffer(-48,join_style=2)
                if safe.is_empty:continue
                near=nearest_points(q,safe)[1];cx,cy=round(near.x/2)*2,round(near.y/2)*2
                block=box(cx-32,cy-32,cx+32,cy+32)
                if not poly.contains(block):continue
                if any(block.distance(Polygon(v['polygon']))<64 for v in b.switch_blocks):continue
                choices.append((line.distance(q),q.distance(Point(cx,cy)),si,block,a,z))
        assert choices,('No independent switch pedestal location',e['id'])
        _,distance,si,block,a,z=min(choices,key=lambda v:v[:3]);assert distance<800,(e['id'],distance)
        kind_name,points=b.cells[si];poly=Polygon(points)
        assert poly.contains(block) and b.cell_gates[si]<0
        fragments=compact_parts(poly.difference(block))
        old={f:getattr(b,f)[si] for f in fields}
        def coords(p):return [(round(x),round(y)) for x,y in orient(p,sign=-1).exterior.coords[:-1]]
        b.cells[si]=(kind_name,coords(fragments[0]))
        for p in fragments[1:]+[block]:
            b.cells.append((kind_name,coords(p)))
            for f in fields:getattr(b,f).append(old[f])
        sector=len(b.cells)-1;b.cell_heights[sector]+=64
        # The face points away from its former supporting wall.
        inward=(z[1]-a[1],a[0]-z[0]);points=coords(block)
        faces=[]
        for first,last in zip(points,points[1:]+points[:1]):
            outward=((first[1]-last[1])/64,(last[0]-first[0])/64)
            approach=Point((first[0]+last[0])/2+outward[0]*96,(first[1]+last[1])/2+outward[1]*96)
            if poly.buffer(-32).covers(approach):faces.append((first,last))
        assert faces,('Switch needs a clear radius32 approach',e['id'])
        front=max(faces,key=lambda edge:
                  (edge[1][1]-edge[0][1])*(-inward[0])+(edge[0][0]-edge[1][0])*(-inward[1]))
        b.switch_blocks.append(dict(entity=e['id'],sector=sector,parent=si,polygon=points,
                                    front=list(front),floor=old['cell_heights'],height=64))
        # Subsequent switches may share a room: use the current remaining cells.
        edges=collections.defaultdict(list)
        for i,(_,poly) in enumerate(b.cells):
            for a,z in zip(poly,poly[1:]+poly[:1]):edges[tuple(sorted((a,z)))].append((i,a,z))
    assert len(b.switch_blocks)<=14
    b.shrine_switches=[]
    for identity,cx in ((1602,674),(1603,558)):
        x=(cx-240)*40;cy=(1911.9-2230)*40
        a=(x,round(cy-32));z=(x,round(cy+32))
        sector=next(i for i,(_,p) in enumerate(b.cells) if b.cell_heights[i]==210 and Polygon(p).boundary.covers(LineString([a,z])))
        b.shrine_switches.append(dict(entity=identity,sector=sector,front=[a,z],floor=120,height=90))
    # Insert new vertices into both sides of every shared edge.
    vertices={p for _,poly in b.cells for p in poly};split=[]
    vertices.update(tuple(p) for s in b.shrine_switches for p in s['front'])
    for kind_name,poly in b.cells:
        out=[]
        for a,z in zip(poly,poly[1:]+poly[:1]):
            dx,dy=z[0]-a[0],z[1]-a[1]
            mids=[p for p in vertices if p!=z and (p[0]-a[0])*dy==(p[1]-a[1])*dx and min(a[0],z[0])<=p[0]<=max(a[0],z[0]) and min(a[1],z[1])<=p[1]<=max(a[1],z[1])]
            out+=sorted(mids,key=lambda p:(p[0]-a[0])*dx+(p[1]-a[1])*dy)
        split.append((kind_name,out))
    b.cells=split


def normalize_skies(b,source):
    sectors=source['sector'];protected=set()
    extended_sand=bool(getattr(b,'exterior_sand',[]))
    if not extended_sand:protected.update(v['sector'] for v in b.wall_caps)
    protected.update(v['sector'] for v in getattr(b,'exterior_sand',[]) if v['outer_rim'])
    statue_points=[Point(project(e['placement'][0],e['placement'][2])) for e in b.world['entities']
                   if -2<=e['placement'][1]<=4 and any(n in e.get('model','').lower().replace('\\','/')
                       for n in ('/amon/','/sphinx03/','/tothmonkey/'))]
    for i,p in enumerate(b.polygons):
        q=p.representative_point();q=Point(q.x/40+240,q.y/40+2230)
        if (b.cell_shells[i] or (not extended_sand and any(c['shape'].covers(q) for c in b.solid_columns))
            or any(r['region'].buffer(.1).covers(q) for r in b.shrines)
            or box(544,1790,688,1888).covers(q)
            or any(p.buffer(1).covers(point) for point in statue_points)):
            protected.add(i)
    protected_heights={i:sectors[i]['heightceiling'] for i in protected if i not in {v['sector'] for v in b.switch_blocks}}
    protected.update(s['sector'] for s in b.switch_blocks)
    # Remaining outer footprint boundaries already have source-height sectors.
    # Do not stretch those walls to the common courtyard sky ceiling.
    boundary_caps=set()
    for line in source['linedef']:
        if line['sideback']>=0:continue
        si=source['sidedef'][line['sidefront']]['sector']
        if sectors[si]['textureceiling']=='SSA000':boundary_caps.add(si)
    protected.update(boundary_caps)
    eligible={i for i,s in enumerate(sectors) if s['textureceiling']=='SSA000' and i not in protected}
    graph=collections.defaultdict(set);neighbors=collections.defaultdict(set)
    for l in source['linedef']:
        if l['sideback']<0:continue
        a,c=(source['sidedef'][l[k]]['sector'] for k in ('sidefront','sideback'))
        neighbors[a].add(c);neighbors[c].add(a)
        if a in eligible and c in eligible and abs(sectors[a]['heightfloor']-sectors[c]['heightfloor'])<=48:
            graph[a].add(c);graph[c].add(a)
    common_height=max(1120,max((s['heightfloor']+128 for i,s in enumerate(sectors) if i in eligible),default=1120))
    groups=[]
    while eligible:
        group={min(eligible)};todo=list(group)
        while todo:
            for n in graph[todo.pop()]-group:group.add(n);todo.append(n)
        eligible-=group;areas=collections.defaultdict(float)
        for i in group:areas[sectors[i]['heightceiling']]+=b.polygons[i].area
        height=common_height if extended_sand else max(max(areas,key=areas.get),max(sectors[i]['heightfloor']+128 for i in group))
        # Actual wall-top/column floors must fit below the surrounding sky.
        height=max(height,max((sectors[n]['heightfloor']+128 for i in group for n in neighbors[i]
                               if sectors[n]['textureceiling']=='SSA000'),default=height))
        before={i:sectors[i]['heightceiling'] for i in group}
        for i in group:sectors[i]['heightceiling']=height
        groups.append(dict(sectors=sorted(group),height=height,changed=[i for i in group if before[i]!=height]))
    for s in b.switch_blocks:
        target={tuple(p) for p in s['front']}
        for line in source['linedef']:
            if line['sideback']<0:continue
            ends={tuple(source['vertex'][line[k]][c] for c in ('x','y')) for k in ('v1','v2')}
            if ends!=target:continue
            owners=[source['sidedef'][line[k]]['sector'] for k in ('sidefront','sideback')]
            other=next(i for i in owners if i!=s['sector'])
            sectors[s['sector']]['heightceiling']=sectors[other]['heightceiling'];break
        else:raise ValueError('Switch face lost during sky normalization')
    b.sky_normalization=dict(groups=groups,protected=sorted(protected),protected_heights=protected_heights,boundary_caps=sorted(boundary_caps),shared_exterior_height=common_height if extended_sand else None)
