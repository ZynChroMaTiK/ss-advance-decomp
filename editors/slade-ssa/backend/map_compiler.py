"""Static multi-sector WOD0 preview compiler; original campaign data is not used.

Convex source sectors may be split by the BSP. Splits must land on the integer
WOD0 grid: never round geometry and introduce collision/rendering cracks.
"""
import hashlib
import math
import struct

from map_source import parse, read_source
from png_profile import decode, require
from loading_progress import run

PROFILE = b'{"format":"ssa.map-preview","version":1}\n'
MAX_SECTORS, MAX_LINES, MAX_SEGMENTS, MAX_LEAVES = 128, 384, 768, 256


def cross(a, b, p):
    return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])


def inside(points, p, strict=False):
    # Even/odd crossings support arbitrary simple loops. On shared boundaries
    # prefer the first sector unless placement requires strict containment.
    hit=False
    for i,a in enumerate(points):
        b=points[(i+1)%len(points)]
        c=cross(a,b,p)
        if not c and min(a[0],b[0])<=p[0]<=max(a[0],b[0]) and min(a[1],b[1])<=p[1]<=max(a[1],b[1]):
            return not strict
        if (a[1]>p[1])!=(b[1]>p[1]) and (c>0)==(b[1]>a[1]):hit=not hit
    return hit


def start_clear(poly,p,indexed):
    for i,a in enumerate(poly):
        b=poly[(i+1)%len(poly)]
        dx,dy=b[0]-a[0],b[1]-a[1]
        length=dx*dx+dy*dy
        t=(p[0]-a[0])*dx+(p[1]-a[1])*dy
        if indexed and (t<=0 or t>=length):
            q=a if t<=0 else b
            if (p[0]-q[0])**2+(p[1]-q[1])**2<48**2:return False
        elif cross(a,b,p)**2<48**2*length:return False
    return True


def sector_tree(sectors):
    """Postorder binary hierarchy. Bounds never clip or split sector walls."""
    nodes=[]
    boxes=[(min(x for x,y in poly),min(y for x,y in poly),
            max(x for x,y in poly),max(y for x,y in poly)) for _,poly in sectors]
    def build(ids):
        if len(ids)==1:return 0x8000|ids[0],boxes[ids[0]]
        bounds=tuple((min if k<2 else max)(boxes[i][k] for i in ids) for k in range(4))
        axis=int(bounds[3]-bounds[1]>bounds[2]-bounds[0])
        ids.sort(key=lambda i:(boxes[i][axis]+boxes[i][axis+2],i))
        mid=len(ids)//2
        left,a=build(ids[:mid])
        right,b=build(ids[mid:])
        nodes.append(struct.pack('<8s8h2H4x',b'SSABOX01',*a,*b,left,right))
        return len(nodes)-1,bounds
    build(list(range(len(sectors))))
    return nodes,sectors


def topology(source,extended=False,wide=None):
    vertices, lines, sides, sectors = (source[k] for k in ('vertex','linedef','sidedef','sector'))
    points = [(v['x'], v['y']) for v in vertices]
    if wide is None:wide=extended and any(abs(c)>8192 for p in points for c in p)
    require(1 <= len(sectors) <= (2047 if wide else 512 if extended else MAX_SECTORS) and 3 <= len(lines) <= (5120 if wide else 2048 if extended else MAX_LINES),
            'map exceeds bounded sector/line limits')
    require(len(points) == len(set(points)) and len(points) <= (8192 if wide else 4096 if extended else 512), 'duplicate vertex coordinates or too many vertices')
    bound=32000 if wide else 8192
    require(all(-bound <= c <= bound for p in points for c in p), 'map coordinate range exceeds profile bounds')
    require(all(max(p[d] for p in points)-min(p[d] for p in points) <= (64000 if wide else 16384 if extended else 8192) for d in (0,1)), 'map span exceeds profile bounds')
    edges = [[] for _ in sectors]
    used_sides, used_vertices, pairs = set(), set(), set()
    neighbors = [set() for _ in sectors]
    for i, line in enumerate(lines):
        a, b = line['v1'], line['v2']
        require(all(-32767 <= points[b][d]-points[a][d] <= 32767 for d in (0,1)), 'line vector exceeds signed16 bounds')
        pair = tuple(sorted((a,b)))
        require(pair not in pairs, 'duplicate line; use one shared two-sided portal')
        pairs.add(pair); used_vertices.update((a,b))
        back = line.get('sideback', -1)
        require(line.get('twosided', False) == (back >= 0), 'two-sided flag must agree with back side')
        require(not line.get('dontpegtop',False), 'top pegging is not supported by map preview')
        fence = back >= 0 and sides[line['sidefront']].get('texturemiddle','-') != '-'
        require(not line.get('dontpegbottom',False), 'low railings are unsupported; migrate this map')
        require(line.get('blocking', back < 0) == (back < 0 or fence), 'boundary walls and masked fences must block; other portals must be open')
        for sd, vi, vj in ((0,a,b),(1,b,a)):
            index = line['sidefront'] if not sd else back
            if index < 0: continue
            require(index not in used_sides, 'each side must belong to exactly one line')
            used_sides.add(index)
            edges[sides[index]['sector']].append((vi,vj,i,sd))
        if back >= 0:
            front_sector, back_sector = sides[line['sidefront']]['sector'], sides[back]['sector']
            require(front_sector != back_sector, 'self-referencing lines are unsupported')
            neighbors[front_sector].add(back_sector); neighbors[back_sector].add(front_sector)
    require(len(used_vertices) == len(vertices) and len(used_sides) == len(sides), 'unused vertices/sides are not allowed')
    # Every source sector has exactly one clockwise boundary, including
    # collinear edges used to attach a smaller portal to a longer wall.
    cells = []
    for sector, boundary in enumerate(edges):
        outgoing = {a: (b,li,sd) for a,b,li,sd in boundary}
        require(3 <= len(boundary) <= 512 and len(outgoing) == len(boundary), 'sector needs one closed boundary without branches/holes')
        current = first = min(outgoing)
        ordered, seen = [], set()
        for _ in boundary:
            require(current in outgoing and current not in seen, 'sector boundary is open or disconnected')
            seen.add(current)
            end, li, sd = outgoing[current]
            ordered.append((points[current], points[end], li, sd))
            current = end
        require(current == first, 'sector boundary is open')
        poly = [e[0] for e in ordered]
        require(sum(a[0]*b[1]-b[0]*a[1] for a,b,_,_ in ordered) < 0 and
                (extended or all(cross(a,b,p) <= 0 for a,b,_,_ in ordered for p in poly)),
                'use clockwise sector loops and select sector-tree for concave sectors')
        cells.append((sector,poly))
    # Disallow crossed lines, T junctions without a shared vertex and overlapping
    # collinear edges. Adjacent polygons must share the exact same line record.
    for i, line in enumerate(lines):
        a,b = points[line['v1']],points[line['v2']]
        for other in lines[:i]:
            c,d = points[other['v1']],points[other['v2']]
            if (max(a[0],b[0])<min(c[0],d[0]) or min(a[0],b[0])>max(c[0],d[0]) or
                max(a[1],b[1])<min(c[1],d[1]) or min(a[1],b[1])>max(c[1],d[1])):continue
            q = (cross(a,b,c),cross(a,b,d),cross(c,d,a),cross(c,d,b))
            require(not (q[0]*q[1] < 0 and q[2]*q[3] < 0), 'crossing sector boundaries')
            for p, v, w in ((c,a,b),(d,a,b),(a,c,d),(b,c,d)):
                require(not (p != v and p != w and cross(v,w,p) == 0 and
                             min(v[0],w[0]) <= p[0] <= max(v[0],w[0]) and
                             min(v[1],w[1]) <= p[1] <= max(v[1],w[1])), 'unsplit T junction or overlapping edges')
    boxes=[(min(x for x,y in poly),min(y for x,y in poly),max(x for x,y in poly),max(y for x,y in poly)) for _,poly in cells]
    for i, (_,poly) in enumerate(cells):
        a,b,c,d=boxes[i]
        for j, other in cells[:i]:
            e,f,g,h=boxes[j]
            if c<=e or g<=a or d<=f or h<=b:continue
            require(not any(inside(other,p,True) for p in poly) and not any(inside(poly,p,True) for p in other), 'overlapping sectors')
    reached, pending = set(), [0]
    while pending:
        sector = pending.pop()
        if sector not in reached:
            reached.add(sector); pending.extend(neighbors[sector]-reached)
    require(extended or len(reached) == len(sectors), 'map sectors must be connected through portals')
    return points, cells


def clip(poly, a, b, sign):
    result = []
    for i,p in enumerate(poly):
        q = poly[(i+1)%len(poly)]
        cp,cq = sign*cross(a,b,p),sign*cross(a,b,q)
        if cp >= 0: result.append(p)
        if cp*cq < 0:
            den = cp-cq
            numerator = (p[0]*den+(q[0]-p[0])*cp, p[1]*den+(q[1]-p[1])*cp)
            if numerator[0]%den or numerator[1]%den: return None
            result.append((numerator[0]//den,numerator[1]//den))
    return result


def bsp(cells):
    nodes, leaves = [], []
    def bounds(group):
        p = [p for _, poly in group for p in poly]
        return (min(x for x,y in p),min(y for x,y in p),max(x for x,y in p),max(y for x,y in p))
    def build(group, depth=0):
        require(depth < 48 and len(leaves) < MAX_LEAVES, 'map BSP exceeds preview limits')
        if len(group) == 1 and depth:
            index = len(leaves); leaves.append(group[0]); return 0x8000|index
        candidates = []
        for _, poly in group:
            candidates.extend((a,poly[(i+1)%len(poly)]) for i,a in enumerate(poly))
        if len(group) == 1:
            poly = group[0][1]
            if len(poly) >= 4: candidates = [(poly[0],poly[2])]
            else:
                candidates = [(poly[i],((poly[(i+1)%3][0]+poly[(i+2)%3][0])//2,
                                        (poly[(i+1)%3][1]+poly[(i+2)%3][1])//2)) for i in range(3)
                              if all((poly[(i+1)%3][d]+poly[(i+2)%3][d])%2 == 0 for d in (0,1))]
        best = None
        for a,b in candidates:
            groups = [[],[]]; splits = 0; valid = True
            for sector,poly in group:
                values = [cross(a,b,p) for p in poly]
                if min(values) >= 0: groups[1].append((sector,poly))
                elif max(values) <= 0: groups[0].append((sector,poly))
                else:
                    splits += 1
                    for side,sign in ((0,-1),(1,1)):
                        part = clip(poly,a,b,sign)
                        if part is None: valid = False; break
                        groups[side].append((sector,part))
                    if not valid: break
            if not valid or not all(groups): continue
            score = (splits,abs(len(groups[0])-len(groups[1])),a,b)
            if best is None or score < best[0]: best = (score,a,b,groups)
        require(best is not None, 'BSP needs a non-integer intersection; align vertices/splits to the WOD0 grid')
        _,a,b,groups = best
        children = [build(g,depth+1) for g in groups]
        require(len(nodes) < MAX_LEAVES-1, 'too many BSP nodes')
        index = len(nodes)
        nodes.append(struct.pack('<12h4H',*a,b[0]-a[0],b[1]-a[1],*bounds(groups[0]),*bounds(groups[1]),*children,0,0))
        return index
    build(cells)
    return nodes, leaves


def compile_map(root, map_id, tool, campaign=False):
    report = run(0,2000,tool.validate,root)
    require(not report['errors'], '\n'.join(report['errors']))
    require(not tool.manifest(root)['overrides'],'use Compile Original Texture Overrides for base wall replacements')
    from asset_cache import map_result
    return run(2000,10000,map_result,root,map_id,campaign,tool,lambda:_compile_map(root,map_id,tool,campaign))


def compile_arena(root,map_id,tool):
    """Private arena preview. Never reuse single-player cache keys."""
    report=run(0,2000,tool.validate,root)
    require(not report['errors'],'\n'.join(report['errors']))
    return run(2000,10000,_compile_map,root,map_id,tool,arena=True)


def _compile_map(root, map_id, tool, campaign=False,arena=False):
    from loading_progress import report as loading_status
    loading_status('Building map geometry')
    manifest = tool.manifest(root)
    require(not manifest['overrides'],'use Compile Original Texture Overrides for base wall replacements')
    def asset(identity): return tool.read_json(tool.safe_path(root,manifest['assets'][identity]))
    obj = asset(map_id)
    require(obj['format'] == 'ssa.map' and obj['sourceMap'], 'select a source map definition')
    if arena:
        require(not obj['netricsa'] and not set(obj.get('gameplay',{}))-{'title','arenaRespawn'},
                'arena preview admits placed original pickups, not campaign controllers or NETRICSA')
    require(not any(obj[k] for k in ('geometry','placements')) and (campaign or not (obj['music'] or obj.get('musicEvents') or obj.get('soundEvents') or obj.get('ambientEmitters'))) and
            (campaign or not obj['exits']), 'static map preview does not execute companion gameplay/placements')
    source = parse(read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
    require(obj.get('spatialProfile','bsp') in ('bsp','sector-tree'),'unknown spatial profile')
    indexed=obj.get('spatialProfile')=='sector-tree'
    wide=indexed and any(abs(v[d])>8192 for v in source['vertex'] for d in ('x','y'))
    points,cells = topology(source,indexed,wide)
    lines,sides,sectors,things = (source[k] for k in ('linedef','sidedef','sector','thing'))
    for kind in ('linedef','sector','thing'):
        for element in source[kind]:
            allowed = ('user_ssa_id','user_ssa_elevation') + (('user_ssa_aliases',) if kind in ('linedef','sector') else ()) + (('user_ssa_definition','user_ssa_group') if kind == 'thing' and element.get('type') in (100,101,102) else ()) + (('user_ssa_exit','user_ssa_surface') if campaign and kind == 'sector' else ())
            if arena and kind=='sector':allowed+=('user_ssa_surface',)
            require(not any(value for key,value in element.items() if key.startswith('user_ssa_') and key not in allowed), 'map preview does not execute triggers, non-static actors or movers')
    from gameplay_compiler import resolve_placements
    obj=resolve_placements(obj,things,asset)
    require(all(t.get('type',1) in ((2,3,100,102) if arena else (1,100,101,102)) for t in things),'unsupported runtime placement')
    pads=[t for t in things if t.get('type')==3]
    schedule=0
    if arena:
        from gameplay_compiler import PICKUPS
        cfg=obj['gameplay'];schedule=cfg.pop('arenaRespawn',0)
        require(type(schedule) is int and ((12<=schedule<=15 and 1<=len(pads)<=64) or (schedule==0 and not pads)),
                'arena item pads require an explicit original arenaRespawn schedule 12..15 (at most 64 pads)')
        require(all(not t.get('user_ssa_group') for t in things),'arena pickups cannot use encounter groups')
        require(all(a['type'] in PICKUPS-{48} for a in cfg.get('actors',[])), 'arena pickups cannot include the campaign Ankh')
        require(all(t.get('height',0)==0 and t.get('user_ssa_elevation','floor_relative')=='floor_relative' for t in pads),
                'arena item pads are floor-relative')
        require(len({(t['x'],t['y']) for t in pads})==len(pads),'duplicate arena item pad')
    objects = [t for t in things if t.get('type',1) == 100]
    things = [t for t in things if t.get('type',1) == (2 if arena else 1)]
    require((1<=len(things)<=16 if arena else len(things)==1) and all(t.get('height',0)==0 and
            t.get('user_ssa_elevation','floor_relative')=='floor_relative' for t in things),
            'arena preview needs 1..16 floor-relative type-2 starts' if arena else 'map preview needs one floor-relative player start')
    if arena:
        require(all(s.get('user_ssa_surface','solid')=='solid' for s in sectors),'arena preview requires solid floors')
        for index,t in enumerate(things+pads):
            p=(t['x'],t['y']);matches=[i for i,poly in cells if inside(poly,p,True)]
            require(len(matches)==1,'arena start must be strictly inside one sector')
            poly=cells[matches[0]][1]
            require(start_clear(poly,p,indexed),'arena start needs 48 units of boundary clearance')
            if index<len(things):
                require(all(abs(p[0]-old['x'])>=96 or abs(p[1]-old['y'])>=96 for old in things[:index]),'arena starts need 96 units of separation on at least one axis')
    start = things[0]; position = (start['x'],start['y'])
    containing = [i for i,poly in cells if inside(poly,position,True)]
    require(len(containing) == 1, 'player start must be inside exactly one sector')
    poly = cells[containing[0]][1]
    require(start_clear(poly,position,indexed), 'player start needs 48 units of boundary clearance')
    for s in sectors:
        floor,ceiling = s.get('heightfloor',0),s.get('heightceiling',128)
        require(-2048 <= floor <= 2048 and 128 <= ceiling-floor <= 4096 and s.get('lightlevel',255) == 255, 'unsupported sector height/light')
        require(int(s['texturefloor'][3:]) not in (0,35,255), 'sky/hazard colors are unavailable')
    masked = set(); fence_count = 0
    for line in lines:
        back = line.get('sideback',-1)
        for index,other in ((line['sidefront'],back),(back,line['sidefront'])):
            if index < 0: continue
            side = sides[index]
            middle,upper,lower = (side.get(k,'-') for k in ('texturemiddle','texturetop','texturebottom'))
            if other < 0:
                require(middle != '-' and upper == lower == '-', 'outer walls need only a middle texture')
            else:
                front_sector,back_sector = sectors[side['sector']],sectors[sides[other]['sector']]
                opposite=sides[other].get('texturemiddle','-')
                require(middle.upper()==opposite.upper(), 'fences need the same masked middle texture on both sides')
                if middle != '-':
                    masked.add(middle.upper());fence_count += index == line['sidefront']
                    require(side.get('offsety',0)==0, 'fence vertical offsets are not supported')
                require(front_sector.get('heightceiling',128) <= back_sector.get('heightceiling',128) or upper != '-', 'portal needs an upper texture')
                require(front_sector.get('heightfloor',0) >= back_sector.get('heightfloor',0) or lower != '-', 'portal needs a lower texture')
                require(indexed or min(front_sector.get('heightceiling',128),back_sector.get('heightceiling',128)) >
                        max(front_sector.get('heightfloor',0),back_sector.get('heightfloor',0)), 'closed portals are unsupported')
    family,palette = asset(obj['family']),asset(obj['palette'])['colors']
    aliases = {k.upper():v for k,v in family['aliases'].items()}
    switch_defs=obj.get('gameplay',{}).get('switches',[])
    require(isinstance(switch_defs,list) and all(isinstance(s,dict) and isinstance(s.get('onTexture'),str) for s in switch_defs),'invalid switch texture definitions')
    used = sorted(({side.get(k,'-').upper() for side in sides for k in ('texturetop','texturemiddle','texturebottom')} | {s['onTexture'].upper() for s in switch_defs}) - {'-'})
    require(0 < len(used) <= 64, 'map texture count must be 1..64')
    require(all(alias in aliases for alias in used),'unresolved map texture alias')
    require(fence_count <= (128 if indexed else 16), 'too many fences')
    opaque={side.get(k,'-').upper() for side in sides for k in ('texturetop','texturebottom')} - {'-'}
    opaque.update(sides[l['sidefront']].get('texturemiddle','-').upper() for l in lines if l.get('sideback',-1)<0)
    require(not masked & opaque, 'masked materials may only be used on portal middles')
    textures = []
    for alias in used:
        mat = asset(aliases[alias])
        require(mat['opacity'] == ({'mode':'masked','transparentIndex':0} if alias in masked else {'mode':'opaque'}) and mat['worldUnitsPerTexel'] == 2 and mat['wrapU'] == mat['wrapV'] == 'repeat' and not mat['mips'], 'map preview needs repeating textures at 2 world units per texel, masked only for fences, without authored mips')
        from material_image import load
        im = load(root,mat,palette,tool); w,h = im['width'],im['height']
        sizes=(32,64,128,256,512) if wide else (32,64,128)
        require(w in sizes and h in sizes and im['masked'] == (alias in masked), 'unsupported map preview texture size/transparency')
        textures.append((alias.encode().ljust(8,b'\0'),w,h,bytes(im['pixels'][y*w+x] for x in range(w) for y in range(h))))
    for switch in switch_defs:
        on=switch['onTexture'].upper()
        require(on not in masked,'switch on state must be opaque')
        from map_references import index as identity_index
        line=switch.get('line')
        if isinstance(line,str):line=identity_index(lines).get(line)
        matched=[lines[line]] if type(line) is int and 0<=line<len(lines) else []
        require(len(matched)==1,'unresolved switch line')
        off=sides[matched[0]['sidefront']].get('texturebottom' if matched[0].get('sideback',-1)>=0 else 'texturemiddle','-').upper()
        require(off in used and off not in masked and textures[used.index(off)][1:3]==textures[used.index(on)][1:3],'switch states need equally sized opaque textures')
    nodes,leaves = sector_tree(cells) if indexed else bsp(cells)
    vertices = list(points)
    def vertex(p):
        if p not in vertices: vertices.append(p)
        require(len(vertices) <= (8192 if wide else 4096 if indexed else 1024), 'too many compiled vertices')
        return vertices.index(p)
    edges={(sides[line[k]]['sector'],points[line['v2' if side else 'v1']],points[line['v1' if side else 'v2']]):li
           for li,line in enumerate(lines) for side,k in enumerate(('sidefront','sideback')) if line.get(k,-1)>=0}
    segments,leaf_records = [],[]
    for sector,poly in leaves:
        first = len(segments)
        for j,a in enumerate(poly):
            b = poly[(j+1)%len(poly)]
            for li in ([edges[sector,a,b]] if indexed else range(len(lines))):
                line=lines[li]
                for sd in (0,1):
                    side_index = line['sidefront'] if not sd else line.get('sideback',-1)
                    if side_index < 0 or sides[side_index]['sector'] != sector: continue
                    p,q = points[line['v1' if not sd else 'v2']],points[line['v2' if not sd else 'v1']]
                    if cross(p,q,a) or cross(p,q,b) or (b[0]-a[0])*(q[0]-p[0])+(b[1]-a[1])*(q[1]-p[1]) <= 0: continue
                    # This polygon edge lies on an original wall, not an artificial partition.
                    if not all(min(p[d],q[d]) <= r[d] <= max(p[d],q[d]) for d in (0,1) for r in (a,b)): continue
                    angle = round(math.atan2(q[0]-p[0],q[1]-p[1])*65536/(2*math.pi)) & 65535
                    offset = (sides[side_index].get('offsetx',0)+round(math.hypot(a[0]-p[0],a[1]-p[1]))) & 65535
                    require(offset or not sides[side_index].get('offsetx',0), 'split texture origin hits reserved zero; adjust horizontal offset')
                    segments.append(struct.pack('<8H',vertex(a),vertex(b),li,angle,sd,offset,0,0))
        require(len(segments) > first, 'BSP produced an interior leaf without wall segments; subdivide sectors')
        leaf_records.append(struct.pack('<4H',len(segments)-first,first,sector,0))
    require(len(segments) <= (9216 if wide else 4096 if indexed else MAX_SEGMENTS), 'compiled map exceeds wall segment limit')
    data = bytearray(72); data[:4] = b'WOD0'
    def section(slot,records,count):
        data.extend(b'\0'*(-len(data)%4)); offset = len(data); data.extend(records)
        struct.pack_into('<H',data,6+slot*2,count); struct.pack_into('<I',data,28+slot*4,offset)
        return offset
    section(0,b'',0)
    section(1,b''.join(struct.pack('<8sHHI',name,w,h,0) for name,w,h,_ in textures),len(textures))
    sector_offset = section(2,b'\0'*(20*len(sectors)),len(sectors))
    section(3,b''.join(nodes),len(nodes)); section(4,b''.join(leaf_records),len(leaves))
    section(5,b''.join(segments),len(segments))
    def tex(side,key):
        value = side.get(key,'-').upper(); return 65535 if value == '-' else used.index(value)
    section(6,b''.join(struct.pack('<hh4H',s.get('offsetx',0),s.get('offsety',0),tex(s,'texturetop'),tex(s,'texturemiddle'),tex(s,'texturebottom'),s['sector']) for s in sides),len(sides))
    records = []
    for line in lines:
        record = bytearray(40); back = line.get('sideback',-1)
        struct.pack_into('<2H',record,0,line['v1'],line['v2'])
        struct.pack_into('<4H',record,8,line['sidefront'],back&65535,sides[line['sidefront']]['sector'],sides[back]['sector'] if back >= 0 else 65535)
        struct.pack_into('<H',record,26,(4 | int(line.get('blocking',False))) if back >= 0 else 1); records.append(record)
    section(7,b''.join(records),len(lines))
    section(8,b''.join(struct.pack('<hh',*p) for p in vertices),len(vertices))
    reject_size = ((len(sectors)**2+15)//16)*2; section(9,b'\0'*reject_size,0 if wide and reject_size//2>65535 else reject_size//2)
    block_size=256 if wide else 128
    ox,oy = min(p[0] for p in points)-block_size,min(p[1] for p in points)-block_size
    width,height = (max(p[0] for p in points)-ox)//block_size+2,(max(p[1] for p in points)-oy)//block_size+2
    require(4+width*height+len(lines)+2<=65535,"block grid exceeds WOD0 bounds")
    block = struct.pack('<hhHH',ox,oy,width,height)+struct.pack('<H',4+width*height)*(width*height)
    block += struct.pack('<H',0)+struct.pack('<'+'H'*len(lines),*range(len(lines)))+b'\xff\xff'
    section(10,block,len(block)//2)
    for i,s in enumerate(sectors):
        indices = [j for j,(sector,_) in enumerate(leaves) if sector == i]
        data.extend(b'\0'*(-len(data)%4)); offset = len(data)
        data.extend(struct.pack('<'+'H'*len(indices),*indices))
        struct.pack_into('<hhHHHBBIHH',data,sector_offset+20*i,s.get('heightfloor',0),s.get('heightceiling',128),0,0,len(indices),int(s['texturefloor'][3:]),int(s['textureceiling'][3:]),offset,0,0)
    data.extend(b'\0'*(-len(data)%4)); require(len(data) <= ((1024*1024 if wide else 262140)+(32*len(nodes) if indexed else 0)), 'WOD size exceeds profile limit')
    if len(data)>262140:
        data[:4]=b'WOD1';struct.pack_into('<H',data,4,0)
    else:struct.pack_into('<H',data,4,len(data)//4)
    wod = bytes(data)
    heading = ((90-start.get('angle',0))*65536//360)&65535
    scene = b'SSAMAP01'+hashlib.sha256(wod).digest()+struct.pack('<hh4H',*position,heading,0,len(textures),0)+struct.pack('<256H',*palette)
    for name,w,h,pixels in textures: scene += struct.pack('<8sHHI',name,w,h,len(pixels))+pixels
    from static_objects import compile_objects
    decorations=any(asset(t['user_ssa_definition'])['animation'] or asset(asset(t['user_ssa_definition'])['sprite'])['directions'] != 1 for t in objects)
    if decorations:
        require(indexed and obj.get('gameplay'), 'animated/directional decorations require a sector tree gameplay map')
        from decorative_sprites import compile_decorations
        extension=compile_decorations(root,objects,asset,palette,cells,sectors,position,tool,wide)
    else:
        extension = compile_objects(root,objects,asset,palette,cells,sectors,position,tool,indexed=indexed,wide=wide)
    if arena:
        # The existing scenery validators also own collision/start clearance.
        # Check every respawn marker, without mutating or remapping source art.
        for start in things[1:]+pads:
            p=(start['x'],start['y'])
            if decorations:compile_decorations(root,objects,asset,palette,cells,sectors,p,tool,wide)
            else:compile_objects(root,objects,asset,palette,cells,sectors,p,tool,indexed=indexed,wide=wide)
    profile=PROFILE
    if extension:
        scene = b'SSAMAP02'+scene[8:]+extension
        profile=b'{"format":"ssa.map-preview","version":2}\n'
    if fence_count:
        scene=b'SSAMAP03'+scene[8:50]+struct.pack('<H',bool(extension))+scene[52:]
        profile=b'{"format":"ssa.map-preview","version":3}\n'
    from gameplay_compiler import compile_gameplay
    gameplay=compile_gameplay(root,obj,asset,palette,cells,sectors,tool,lines,sides,used,wide=wide)
    surface_names={'solid':0,'water':1,'lava':2}
    require(all(s.get('user_ssa_surface','solid') in surface_names for s in sectors),'unknown sector surface')
    surfaces=bytes(surface_names[s.get('user_ssa_surface','solid')] for s in sectors)
    architecture=(indexed or len(sectors)>16 or len(lines)>96 or len(segments)>96 or len(vertices)>256 or len(leaves)>64 or any(surfaces)
                  or any(max(p[d] for p in points)-min(p[d] for p in points)>4096 for d in (0,1)))
    require(not architecture or gameplay,'extended architecture requires gameplay profile v4')
    # Water is classified by palette index in every renderer. Reject conflicting
    # roles so a dry trim cannot accidentally acquire reflections.
    if architecture:
        for color in {int(s['texturefloor'][3:]) for s in sectors}:
            roles={surfaces[i]==1 for i,s in enumerate(sectors) if int(s['texturefloor'][3:])==color}
            require(len(roles)==1,'water and dry floors must use distinct palette indices')
        require(not surfaces[containing[0]],'start must be on solid ground')
        from map_references import index as identity_index
        sector_ids=identity_index(sectors)
        for m in obj.get('gameplay',{}).get('movers',[]):
            target=m['sector'];target=sector_ids[target] if isinstance(target,str) else target
            require(not surfaces[target],'movers must be on solid ground')
    if gameplay:
        scene=b'SSAMAP04'+scene[8:50]+struct.pack('<H',bool(extension)|(bool(masked)<<1)|(bool(gameplay[10]&8)<<2)|(bool(gameplay[10]&16)<<4)|(bool(architecture)<<5)|(bool(indexed)<<13)|(bool(gameplay[10]&32)<<7)|(bool(wide)<<8)|(bool(gameplay[10]&64)<<9)|(bool(decorations)<<11))+scene[52:]+gameplay
        profile=b'{"format":"ssa.map-preview","version":4}\n'
    if architecture:scene+=b'SSAARCH1'+struct.pack('<HH',len(sectors),0)+surfaces
    require(len(scene)+len(wod)+len(profile)+512<=8*1024*1024,'compiled map exceeds 8 MiB admission limit')
    result={'map.wod':wod,'preview.json':profile,'scene.bin':scene}
    if arena:
        items=bool(pads or obj['gameplay'].get('actors'))
        result['starts.bin']=(b'SSAAST02' if items else b'SSAAST01')+struct.pack('<4H',len(things),len(things),len(pads),schedule)+b''.join(
            struct.pack('<hhHH',t['x'],t['y'],(((90-t.get('angle',0))*65536//360)&65535)>>8,0) for t in things+pads)
        require(sum(map(len,result.values()))+1024<=8*1024*1024,'compiled arena exceeds 8 MiB admission limit')
    return result


def export(root,map_id,output,tool):
    require(output.suffix.lower() == '.zip' and not output.resolve().is_relative_to(root.resolve()), 'save the development .zip outside the authoring mod')
    tool.write_zip(output,compile_map(root,map_id,tool))
    return f'Compiled static map preview: {output}\nRun the native game with --map-preview "{output}". Use Save Mod Archive for an editable .gro campaign.'


def export_arena(root,map_id,output,tool):
    from arena_editor import export
    return export(root,map_id,output,tool)
