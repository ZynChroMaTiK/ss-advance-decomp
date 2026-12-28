"""Deterministic convex-room WOD0 compiler and development preview ZIP.

This deliberately bounded profile is not the final .ssamod format. Unsupported
authoring features fail instead of silently disappearing from the preview.
"""
import hashlib
import math
import struct

from png_profile import decode, require
from map_source import parse, read_source

PROFILE = b'{"format":"ssa.room-preview","version":1}\n'


def compile_room(root, map_id, tool):
    report = tool.validate(root)
    require(not report['errors'], '\n'.join(report['errors']))
    manifest = tool.manifest(root)
    require(not manifest['overrides'],'use Compile Original Texture Overrides for base wall replacements')
    def asset(identity):
        return tool.read_json(tool.safe_path(root, manifest['assets'][identity]))
    obj = asset(map_id)
    require(obj['format'] == 'ssa.map', 'select a map definition ID')
    require(obj['sourceMap'] and not any(obj[key] for key in ('geometry','placements','music','netricsa','exits','sky')),
            'room preview requires source geometry without companion gameplay/placements')
    source = parse(read_source(tool.safe_path(root,obj['sourceMap']).read_bytes()))
    vertices, lines, sides, sectors, things = (source[k] for k in ('vertex','linedef','sidedef','sector','thing'))
    n = len(vertices)
    require(4 <= n <= 64 and len(lines) == len(sides) == n and len(sectors) == 1,
            'room preview supports one closed convex sector with 4..64 vertices')
    require(len(things) == 1 and things[0].get('type',1) == 1 and things[0].get('height',0) == 0 and
            things[0].get('user_ssa_elevation','floor_relative') == 'floor_relative',
            'room preview requires exactly one floor-relative player start at height zero')
    for kind in ('linedef','sector','thing'):
        for element in source[kind]:
            require(not any(value for key,value in element.items() if key.startswith('user_ssa_') and
                            key not in ('user_ssa_id','user_ssa_aliases','user_ssa_elevation')), 'room preview does not execute triggers, actors or movers')
    sector = sectors[0]
    floor, ceiling = sector.get('heightfloor',0), sector.get('heightceiling',128)
    require(-2048 <= floor <= 2048 and 128 <= ceiling-floor <= 4096, 'room preview height range exceeded')
    fc, cc = (int(sector[k][3:]) for k in ('texturefloor','textureceiling'))
    require(fc not in (0,35,255) and cc != 0, 'room preview requires solid colors; sky and legacy hazard indices are unavailable')
    require(sector.get('lightlevel',255) == 255, 'room preview does not implement sector lighting')
    for vertex in vertices:
        require(-8192 <= vertex['x'] <= 8192 and -8192 <= vertex['y'] <= 8192, 'room coordinate range is -8192..8192')
    outgoing = {}
    used_sides = set()
    for index,line in enumerate(lines):
        require(line['v1'] not in outgoing and line.get('sideback',-1) == -1 and not line.get('twosided',False) and
                line.get('blocking',True) and not line.get('dontpegtop',False) and not line.get('dontpegbottom',False),
                'room boundary must be a unique closed one-sided blocking loop')
        outgoing[line['v1']] = index
        side = line['sidefront']
        require(side not in used_sides and sides[side]['sector'] == 0, 'room sides must be unique and in sector zero')
        used_sides.add(side)
    order, seen, current = [], set(), 0
    for _ in range(n):
        require(current in outgoing and current not in seen, 'room boundary is disconnected or open')
        seen.add(current)
        line = outgoing[current]
        order.append(line)
        current = lines[line]['v2']
    require(current == 0 and len(seen) == n, 'room boundary must close')
    points = [(vertices[lines[i]['v1']]['x'],vertices[lines[i]['v1']]['y']) for i in order]
    xs, ys = zip(*points)
    require(max(xs)-min(xs) <= 4096 and max(ys)-min(ys) <= 4096, 'room span exceeds 4096 units')
    start = things[0]
    for i,(ax,ay) in enumerate(points):
        bx,by = points[(i+1)%n]
        dx,dy = bx-ax,by-ay
        # Every other vertex strictly right of each edge proves clockwise,
        # convex and non-self-intersecting geometry (not merely local turns).
        for j,(x,y) in enumerate(points):
            if j not in (i,(i+1)%n):
                require(dx*(y-ay)-dy*(x-ax) < 0, 'room must be strictly convex and clockwise')
        cross = dx*(start['y']-ay)-dy*(start['x']-ax)
        require(cross < 0 and cross*cross >= 48*48*(dx*dx+dy*dy), 'player start needs 48 units of wall clearance')
    family = asset(obj['family'])
    aliases = {key.upper():value for key,value in family['aliases'].items()}
    used = sorted({sides[line['sidefront']].get('texturemiddle','-').upper() for line in lines})
    require(len(used) <= 64 and '-' not in used, 'every room wall needs an opaque middle texture')
    palette = asset(obj['palette'])['colors']
    textures = []
    for alias in used:
        mat = asset(aliases[alias])
        require(mat['opacity'] == {'mode':'opaque'} and mat['worldUnitsPerTexel'] == 2 and
                mat['wrapU'] == mat['wrapV'] == 'repeat' and not mat['mips'],
                'room preview needs opaque repeating textures at 2 world units per texel, without authored mips')
        from material_image import load
        im = load(root,mat,palette,tool)
        w,h = im['width'],im['height']
        require(w in (32,64,128) and h in (32,64,128) and not im['masked'],
                'room texture dimensions must be 32, 64 or 128, opaque')
        pixels = bytes(im['pixels'][y*w+x] for x in range(w) for y in range(h))
        textures.append((alias.encode().ljust(8,b'\0'),w,h,pixels))
    for side in sides:
        require(side.get('texturetop','-') == side.get('texturebottom','-') == '-', 'room preview does not use upper/lower textures')
    # Canonicalize polygon order; line/side/segment i refer to the same edge.
    data = bytearray(72)
    data[:4] = b'WOD0'
    def section(slot, records, count):
        while len(data)%4:
            data.append(0)
        offset = len(data)
        data.extend(records)
        struct.pack_into('<H',data,6+slot*2,count)
        struct.pack_into('<I',data,28+slot*4,offset)
        return offset
    section(0,b'',0)  # Placement metadata is authoritative; no legacy things.
    section(1,b''.join(struct.pack('<8sHHI',name,w,h,0) for name,w,h,_ in textures),len(textures))
    sec = section(2,struct.pack('<hhHHHBBIHH',floor,ceiling,0,0,2,fc,cc,0,0,0),1)
    ax,ay = points[0]; bx,by = points[2]
    def bbox(p):
        x,y=zip(*p)
        return (min(x),min(y),max(x),max(y))
    node = struct.pack('<12h4H',ax,ay,bx-ax,by-ay,*bbox(points[2:]+points[:1]),*bbox(points[:3]),0x8001,0x8000,0,0)
    section(3,node,1)
    section(4,struct.pack('<8H',2,0,0,0,n-2,2,0,0),2)
    segments, side_records, line_records = bytearray(),bytearray(),bytearray()
    for i,(x,y) in enumerate(points):
        x2,y2 = points[(i+1)%n]
        # SSA headings are clockwise from +Y, unlike Doom's +X CCW angles.
        angle = round(math.atan2(x2-x,y2-y)*65536/(2*math.pi)) & 65535
        segments.extend(struct.pack('<8H',i,(i+1)%n,i,angle,0,0,0,0))
        side = sides[lines[order[i]]['sidefront']]
        side_records.extend(struct.pack('<hh4H',side.get('offsetx',0),side.get('offsety',0),65535,used.index(side['texturemiddle'].upper()),65535,0))
        line = bytearray(40)
        struct.pack_into('<2H',line,0,i,(i+1)%n)
        struct.pack_into('<4H',line,8,i,65535,0,65535)
        struct.pack_into('<H',line,26,1)
        line_records.extend(line)
    section(5,segments,n)
    section(6,side_records,n)
    section(7,line_records,n)
    section(8,b''.join(struct.pack('<hh',x,y) for x,y in points),n)
    section(9,b'\0\0',1)
    # Conservative cells include every line. This is correct for collision/rays,
    # bounded to 64 edges, and avoids corner omissions at cell boundaries.
    ox,oy = min(xs)-128,min(ys)-128
    width,height = (max(xs)-ox)//128+2,(max(ys)-oy)//128+2
    offset = 4+width*height
    block = struct.pack('<hhHH',ox,oy,width,height)+struct.pack('<H',offset)*(width*height)
    block += struct.pack('<H',0)+struct.pack('<'+'H'*n,*range(n))+b'\xff\xff'
    section(10,block,len(block)//2)
    while len(data)%4:
        data.append(0)
    struct.pack_into('<I',data,sec+12,len(data))
    data.extend(struct.pack('<HH',0,1))  # Sector's subsector list.
    require(len(data) <= 262140, 'compiled WOD0 exceeds size field')
    struct.pack_into('<H',data,4,len(data)//4)
    wod = bytes(data)
    heading = ((90-start.get('angle',0))*65536//360) & 65535
    scene = b'SSAROOM1'+hashlib.sha256(wod).digest()+struct.pack('<hh4H',start['x'],start['y'],heading,0,len(textures),0)
    scene += struct.pack('<256H',*palette)
    for name,w,h,pixels in textures:
        scene += struct.pack('<8sHHI',name,w,h,len(pixels))+pixels
    return {'map.wod':wod,'preview.json':PROFILE,'scene.bin':scene}


def export(root, map_id, output, tool):
    require(output.suffix.lower() == '.zip', 'development room preview uses .zip, not .ssamod')
    require(not output.resolve().is_relative_to(root.resolve()), 'write compiled previews outside the authoring mod')
    entries = compile_room(root,map_id,tool)
    tool.write_zip(output,entries)
    return f'Compiled convex room preview: {output}\nRun the native game with --room-preview "{output}". Full mod export remains unavailable.'
