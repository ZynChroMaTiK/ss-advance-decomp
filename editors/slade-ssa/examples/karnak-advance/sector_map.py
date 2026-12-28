"""Build ordinary SSA sectors and sidedefs from the offline brush footprint."""
from shapely.geometry import Polygon,Point,box
from PIL import Image
import map_source
from wall_mapping import Walls


def build(b):
    from create import rgb,SCALE
    b.geometry()
    from wall_caps import install as install_wall_caps
    install_wall_caps(b)
    from layout_refinement import switch_blocks,normalize_skies
    switch_blocks(b)
    from exterior_sand import install as install_exterior_sand
    install_exterior_sand(b)
    # Narrow angled frame returns can survive the floor partition as one cell;
    # exterior facade strips are appended after roof classification. Close these
    # existing architectural cells too, without roofing a whole courtyard.
    b.door_roof_repairs=[]
    for i,(kind,points) in enumerate(b.cells):
        if b.cell_roofs[i] or any(c['sector']==i for c in b.wall_caps+b.exterior_sand):continue
        p=Polygon(points);q=p.representative_point();source_q=Point(q.x/SCALE+240,q.y/SCALE+2230)
        if any(c['shape'].covers(source_q) for c in b.solid_columns):continue
        covers=[r for r in b.door_roofs if p.intersection(box((r['shape'].bounds[0]-240)*SCALE,(r['shape'].bounds[1]-2230)*SCALE,(r['shape'].bounds[2]-240)*SCALE,(r['shape'].bounds[3]-2230)*SCALE)).area>1]
        if not covers:continue
        shell=i<len(b.cell_shells) and b.cell_shells[i]
        assert shell or p.area<=16*SCALE*SCALE,('Door roof would consume courtyard',i,p.area)
        ceiling=b.cell_shell_heights[i] if shell else max(r['ceiling'] for r in covers)
        b.cell_roofs[i]=max(b.cell_heights[i]+128,ceiling);b.cell_skies[i]=0;b.cells[i]=('inside',points)
        b.door_roof_repairs.append(dict(sector=i,facade=bool(shell),area=p.area,ceiling=b.cell_roofs[i]))
    source={k:[] for k in map_source.KINDS};b.source=source
    b.polygons=[Polygon(poly) for _,poly in b.cells]
    points=sorted({p for _,poly in b.cells for p in poly});indices={p:i for i,p in enumerate(points)}
    source['vertex']=[dict(x=x,y=y,user_ssa_id=f'v{i}') for i,(x,y) in enumerate(points)]
    def color(target,excluded=()):
        return min((i for i in range(1,255) if i not in excluded),key=lambda i:sum((a-z)**2 for a,z in zip(rgb(b.palette[i]),target)))
    roof=color((87,76,57));water=color((35,82,110));ground_colors={}
    for name in set(b.cell_ground):
        ground_colors[name]=color(b.resources.image(name).resize((1,1),Image.Resampling.BOX).getpixel((0,0)),(35,water))
    for i,(kind,poly) in enumerate(b.cells):
        floor=b.cell_heights[i];ceiling=b.cell_roofs[i]
        source['sector'].append(dict(heightfloor=floor,heightceiling=max(floor+128,ceiling) if ceiling else b.cell_skies[i],
            texturefloor=f'SSA{water if kind=="water" else ground_colors[b.cell_ground[i]]:03}',
            textureceiling=f'SSA{roof:03}' if ceiling else 'SSA000',lightlevel=255,user_ssa_id=f'sector-{i}',
            user_ssa_surface='water' if kind=='water' else 'solid'))
    edges={}
    for si,(_,poly) in enumerate(b.cells):
        for a,z in zip(poly,poly[1:]+poly[:1]):
            sd=len(source['sidedef']);source['sidedef'].append(dict(sector=si,offsetx=0,offsety=0,texturetop='-',texturemiddle='-',texturebottom='-',user_ssa_id=f'side-{sd}'))
            key=tuple(sorted((a,z)))
            if key in edges:
                line=source['linedef'][edges[key]];assert line['sideback']==-1
                line.update(sideback=sd,twosided=True,blocking=False)
            else:
                edges[key]=len(source['linedef'])
                source['linedef'].append(dict(v1=indices[a],v2=indices[z],sidefront=sd,sideback=-1,twosided=False,blocking=True,user_ssa_id=f'line-{len(edges)-1}'))
    walls=Walls(b)
    boundary_tops={}
    for line in source['linedef']:
        if line['sideback']>=0:continue
        si=source['sidedef'][line['sidefront']]['sector'];sec=source['sector'][si]
        if sec['textureceiling']!='SSA000' or any(v['sector']==si for v in b.exterior_sand):continue
        a,z=[(points[line[k]][0]/SCALE+240,points[line[k]][1]/SCALE+2230) for k in ('v1','v2')]
        top=walls.top(a,z,sec['heightfloor'])
        if si<len(b.cell_shells) and b.cell_shells[si]:top=b.cell_shell_heights[si]
        mid=Point((a[0]+z[0])/2,(a[1]+z[1])/2)
        for door in b.door_frames:
            if box(*door['closure_bounds']).buffer(.06).covers(mid):top=max(top,round(door['top']*SCALE))
        boundary_tops[si]=max(boundary_tops.get(si,0),top,sec['heightfloor']+128)
    for si,top in boundary_tops.items():source['sector'][si]['heightceiling']=min(top,source['sector'][si]['heightfloor']+4096)
    normalize_skies(b,source)
    for line in source['linedef']:
        endpoints=[points[line[k]] for k in ('v1','v2')]
        ends=[(x/SCALE+240,y/SCALE+2230) for x,y in endpoints]
        for side_id,other_id,a,z in ((line['sidefront'],line['sideback'],*ends),(line['sideback'],line['sidefront'],*ends[::-1])):
            if side_id<0:continue
            side=source['sidedef'][side_id];s=source['sector'][side['sector']];floor=s['heightfloor'];ceiling=s['heightceiling']
            if other_id<0:
                tex,x,y=walls.map(a,z,floor,ceiling,ceiling)
                if side['sector']<len(b.cell_shells) and b.cell_shells[side['sector']]:
                    # A facade spans several stacked source room bands. Do not
                    # repeat a window frieze over its full height; use the
                    # original exterior base masonry at the existing density.
                    tex=b.frame_material();x=round((a[0]+a[1])*SCALE)%256;y=round(ceiling)%256
                side.update(texturemiddle=tex,offsetx=x,offsety=y)
                continue
            other=source['sector'][source['sidedef'][other_id]['sector']]
            upper=ceiling>other['heightceiling'];lower=floor<other['heightfloor']
            # Adjacent skies need no physical lintel, but the consumer still
            # requires a valid upper texture when virtual heights differ.
            if upper:
                low=other['heightceiling'];tex,x,y=walls.map(a,z,low,ceiling,ceiling)
                side.update(texturetop=tex,offsetx=x,offsety=y)
            if lower:
                high=min(ceiling,other['heightfloor']);tex,x,y=walls.map(a,z,floor,high,other['heightfloor'])
                side['texturebottom']=tex
                if not upper:side.update(offsetx=x,offsety=y)
    b.column_sector_ids=[]
    for i,poly in enumerate(b.polygons):
        q=poly.representative_point();q=Point(q.x/SCALE+240,q.y/SCALE+2230)
        column=next((v for v in b.solid_columns if v['shape'].covers(q)),None)
        if not column:continue
        b.column_sector_ids.append(i)
        tex=b.material(column['texture'])
        for line in source['linedef']:
            if line['sideback']<0:continue
            for inside,outside in ((line['sidefront'],line['sideback']),(line['sideback'],line['sidefront'])):
                if source['sidedef'][inside]['sector']==i:
                    source['sidedef'][outside].update(texturebottom=tex,offsetx=0,offsety=0)
    frame=b.frame_material();b.movers=[];b.door_movers={}
    # Flat exterior aprons must not lower the final landing between the four
    # entry treads and the original shrine doorway. These are existing cells.
    landing_ids=[]
    for bounds in ((663,1908,664,1916),(568,1908,569,1916)):
        landing=box((bounds[0]-240)*SCALE,(bounds[1]-2230)*SCALE,(bounds[2]-240)*SCALE,(bounds[3]-2230)*SCALE)
        matches=[i for i,p in enumerate(b.polygons) if p.equals(landing)]
        assert len(matches)==1,('Shrine landing needs a dedicated cell',bounds)
        si=matches[0];source['sector'][si]['heightfloor']=120;b.cell_heights[si]=120;landing_ids.append(si)
    b.shrine_landing_sector_ids=landing_ids
    for line in source['linedef']:
        if line['sideback']<0:continue
        for inside,outside in ((line['sidefront'],line['sideback']),(line['sideback'],line['sidefront'])):
            if source['sidedef'][inside]['sector'] in landing_ids:
                other=source['sidedef'][outside]
                if source['sector'][other['sector']]['heightfloor']<120:other.update(texturebottom=frame,offsetx=0,offsety=0)

    # The central supports are masonry blocks; source switch trim must not be
    # repeated over their other faces. The actual eye panels are mounted later.
    for line in source['linedef']:
        if line['sideback']<0:continue
        a,c=(source['sidedef'][line[k]] for k in ('sidefront','sideback'))
        for low,high in ((a,c),(c,a)):
            if source['sector'][high['sector']]['heightfloor']==210 and source['sector'][low['sector']]['heightfloor']<210:
                low.update(texturebottom=frame,offsetx=0,offsety=0)
    for i,gi in enumerate(b.cell_gates):
        if gi<0:continue
        d=b.source_doors[gi];s=source['sector'][i];lower=s['heightfloor'];upper=s['heightceiling']
        if d['kind']=='lift':upper=lower+round((d['top']-d['bottom'])*SCALE)
        b.door_movers.setdefault(gi,[]).append(len(b.movers))
        b.movers.append(dict(sector=i,kind=d['kind'],lower=lower,upper=upper,speed=4,waitTicks=180,radius=400))
        tex=b.door_material(gi,d,lower,upper) if d['kind']=='door' else b.material(d['texture'])
        for line in source['linedef']:
            if line['sideback']<0:continue
            front,back=(source['sidedef'][line[k]] for k in ('sidefront','sideback'))
            for inside,outside in ((front,back),(back,front)):
                if inside['sector']!=i:continue
                if d['kind']=='door' and source['sector'][outside['sector']]['heightfloor']>=upper:
                    # Solid wall-top sectors seal lateral jambs; only the
                    # walkable front/back approach faces carry moving panels.
                    inside.update(texturebottom=frame,offsetx=0,offsety=0)
                    outside.update(texturetop=frame,offsetx=0,offsety=0)
                    continue
                outside['texturetop']=tex;outside['offsetx']=outside['offsety']=0
                if d['kind']=='door':
                    # A front can be split by adjoining room cells. Keep one
                    # continuous panel phase instead of restarting each piece.
                    start,end=(source['vertex'][line[k]] for k in (('v1','v2') if outside is front else ('v2','v1')))
                    axis='x' if d['horizontal'] else 'y';lo=d['shape'].bounds[0 if axis=='x' else 1]
                    hi=d['shape'].bounds[2 if axis=='x' else 3];offset=240 if axis=='x' else 2230
                    lower_edge=round((lo-offset)*SCALE);upper_edge=round((hi-offset)*SCALE)
                    outside['offsetx']=(start[axis]-lower_edge) if end[axis]>start[axis] else (upper_edge-start[axis])
                if d['kind']=='door':inside['texturetop']=frame;inside['offsetx']=inside['offsety']=0
    # Use one masonry course for the adapted door recess, including its fixed
    # jambs and lintel. Nearest-source-face mapping can otherwise choose a
    # painted frieze on one tiny split and plain stone on the next.
    door_recess_sides=[]
    for line in source['linedef']:
        a,z=[points[line[k]] for k in ('v1','v2')]
        midpoint=Point((a[0]+z[0])/(2*SCALE)+240,(a[1]+z[1])/(2*SCALE)+2230)
        if not any(d['shape'].buffer(4.01,cap_style=3,join_style=2).covers(midpoint) for d in b.door_frames):continue
        for side_id in (line['sidefront'],line['sideback']):
            if side_id<0:continue
            side=source['sidedef'][side_id]
            # Moving front/back panels retain their independent aligned phase.
            if any(str(side[k]).startswith('KD') for k in ('texturetop','texturemiddle','texturebottom')):continue
            changed=False
            for key in ('texturetop','texturemiddle','texturebottom'):
                if side[key]!='-':side[key]=frame;changed=True
            if changed:
                start=a if side_id==line['sidefront'] else z
                end=z if side_id==line['sidefront'] else a
                axis=0 if a[1]==z[1] else 1
                side['offsetx']=(start[axis] if end[axis]>start[axis] else -start[axis])%256
                origin=source['sector'][side['sector']]['heightceiling']
                if side['texturemiddle']=='-' and side['texturetop']=='-':
                    opposite=line['sideback'] if side_id==line['sidefront'] else line['sidefront']
                    if opposite>=0:origin=source['sector'][source['sidedef'][opposite]['sector']]['heightfloor']
                side['offsety']=(-origin)%256
                door_recess_sides.append(side_id)
    for block in b.switch_blocks:
        for line in source['linedef']:
            if line['sideback']<0:continue
            for inside,outside in ((line['sidefront'],line['sideback']),(line['sideback'],line['sidefront'])):
                if source['sidedef'][inside]['sector']==block['sector']:
                    source['sidedef'][outside].update(texturebottom=frame,offsetx=0,offsety=0)
    b.wall_report=dict(mapping_variants=len(walls.cache),nearest_face_fallbacks=walls.fallbacks,
        sloped_faces_ignored=True,arched_door_surfaces_replaced=walls.arch_replacements,
        source_materials=sorted({k[0] for k in walls.cache}),
        exterior_shells=[dict(floor=s['floor'],height=s['height'],footprint=s['footprint']) for s in b.exterior_shells],
        exterior_shell_cells=sum(b.cell_shells),
        column_sector_ids=b.column_sector_ids,
        column_volumes=[dict(entities=v['entities'],bounds=list(v['shape'].bounds),top=v['top'],source_top=v['source_top']) for v in b.solid_columns],
        sector_only_sky=True,
        texture_mapping=walls.texture_audit,
        door_recess_sides=door_recess_sides,
        door_roof_repairs=b.door_roof_repairs,
        exterior_shell_sector_ids=[i for i,v in enumerate(b.cell_shells) if v],
        method='Source face material, orthogonalized UV axes and phase; ordinary SSA sidedefs')
    assert len(b.movers)<=25 and len(source['linedef'])<=5120,(len(b.movers),len(source['linedef']))
    return ground_colors
