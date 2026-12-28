"""Bounded static billboards: one frame, two world units/texel, shared palette."""
import struct
from png_profile import decode, require


def compile_objects(root, things, asset, palette, cells, sectors, start, tool, indexed=False,wide=False,image_cache=None):
    from map_compiler import inside, cross
    require(len(things) <= (256 if wide else 64 if indexed else 16), 'static sprite profile object limit exceeded (256 wide / 64 indexed / 16 BSP)')
    limit=512 if wide else 128
    records, solids = [], []
    for thing in things:
        require(thing.get('type') == 100, 'only static sprite objects (type 100) are supported')
        obj = asset(thing.get('user_ssa_definition', ''))
        require(obj['format'] == 'ssa.object' and not any(obj[k] for k in
                ('animation','interaction','health','drops','effects')), 'static objects cannot animate, interact, take damage or emit effects')
        sprite = asset(obj['sprite'])
        require(sprite['directions'] == 1 and len(sprite['frames']) == 1, 'static sprite needs one frame and one direction')
        frame = sprite['frames'][0]
        require(set(frame) == {'name','rect','pivot'}, 'unsupported static sprite frame fields')
        x0,y0,w,h = frame['rect']
        require(8 <= w <= limit and 8 <= h <= limit and w % 2 == 0 and
                frame['pivot'] == [w//2,h] and sprite['worldSize'] == [2*w,2*h],
                'static sprite needs 8..128 pixel dimensions, even width, bottom-center pivot and 2 world units/texel')
        if image_cache is None: image_cache={}
        if sprite['image'] not in image_cache:image_cache[sprite['image']]=decode(tool.safe_path(root,sprite['image']).read_bytes(),palette)
        im = image_cache[sprite['image']]
        require(im['masked'], 'static sprite requires index-0 transparency')
        from asset_cache import sprite_columns
        pixels = sprite_columns(im,frame['rect'])
        require(any(pixels), 'static sprite cannot be completely transparent')
        collision = obj['collision']; radius = height = 0
        if collision == {'shape':'none'}: pass
        else:
            require(set(collision) == {'shape','radius','height'} and collision['shape'] == 'cylinder', 'static collision must be none or cylinder')
            radius,height = collision['radius'],collision['height']
            require(type(radius) is int and 1 <= radius <= (128 if wide else 32) and type(height) is int and 1 <= height <= (1024 if wide else 256),
                    'static cylinder exceeds profile radius/height bounds')
        p = (thing['x'],thing['y'])
        containing = [(i,poly) for i,poly in cells if inside(poly,p,True)]
        require(len(containing) == 1, 'object must be strictly inside one sector')
        index,poly = containing[0]; sector = sectors[index]
        z = thing.get('height',0)
        if thing.get('user_ssa_elevation','floor_relative') == 'floor_relative': z += sector.get('heightfloor',0)
        require(sector.get('heightfloor',0) <= z and z+max(2*h,height) <= sector.get('heightceiling',128), 'object exceeds sector vertical bounds')
        if radius:
            # Imported props may straddle cell cuts/walls or overlap, as Doom
            # permits. Their center, radius, height and start clearance remain bounded.
            if not indexed:
                require(all(cross(a,poly[(i+1)%len(poly)],p)**2 >= radius**2*((poly[(i+1)%len(poly)][0]-a[0])**2+(poly[(i+1)%len(poly)][1]-a[1])**2)
                            for i,a in enumerate(poly)), 'solid object intersects sector boundary')
            require(sum((p[i]-start[i])**2 for i in (0,1)) >= (radius+32)**2, 'solid object overlaps player start')
            for q,qz,qr,qh in ([] if indexed else solids):
                require(z >= qz+qh or qz >= z+height or sum((p[i]-q[i])**2 for i in (0,1)) >= (radius+qr)**2, 'solid objects overlap')
            solids.append((p,z,radius,height))
        records.append(struct.pack('<hhh5H',*p,z,w,h,radius,height,0)+pixels)
    return struct.pack('<HH',len(records),0)+b''.join(records) if records else b''
