"""Bounded, shared directional/animated scenery. No behavior or event execution."""
import struct
from png_profile import decode, require


def compile_decorations(root, things, asset, palette, cells, sectors, start, tool, wide):
    from static_objects import compile_objects
    resources, records, lookup, images = [], [], {}, {}
    total = 0
    for thing in things:
        obj = asset(thing['user_ssa_definition'])
        sprite = asset(obj['sprite'])
        directions = sprite['directions']
        require(type(directions) is int and directions in (1,8), 'decoration directions must be 1 or 8 (full, unmirrored views)')
        frames = sprite['frames']
        require(len(frames) % directions == 0, 'direction banks need equal frame counts')
        count = len(frames)//directions
        require(1 <= count <= 32, 'decoration needs 1..32 frames per direction')
        names = [f['name'] for f in frames]
        require(len(set(names)) == len(names), 'decoration frame names must be unique')
        sequence, loop = [(0,1)], True
        if obj['animation']:
            anim = asset(obj['animation'])
            require(anim['sprite'] == obj['sprite'] and not anim['events'] and set(anim['sequences']) == {'idle'}, 'decorations support only an event-free idle sequence')
            seq = anim['sequences']['idle']
            require(set(seq) == {'frames','loop'} and type(seq['loop']) is bool, 'invalid decoration sequence')
            require(1 <= len(seq['frames']) <= 64, 'decoration sequence needs 1..64 steps')
            sequence, loop = [], seq['loop']
            for step in seq['frames']:
                require(set(step) == {'frame','ticks'} and step['frame'] in names[:count] and type(step['ticks']) is int and 1 <= step['ticks'] <= 3600, 'invalid decoration frame/duration')
                sequence.append((names.index(step['frame']),step['ticks']))
        else:
            require(count == 1, 'multiple temporal frames need an animation')
        # Reuse all existing placement, collision, height and palette admission.
        first = frames[0]
        def still(ref):
            value = asset(ref)
            if ref == obj['id']: return dict(value,animation='')
            if ref == sprite['id']: return dict(value,directions=1,frames=[first])
            return value
        legacy = compile_objects(root,[thing],still,palette,cells,sectors,start,tool,indexed=True,wide=wide,image_cache=images)
        x,y,z,w,h,radius,height,_ = struct.unpack_from('<hhh5H',legacy,4)
        key = (obj['sprite'],obj['animation'])
        if key not in lookup:
            image = images[sprite['image']]
            pixels = []
            for frame in frames:
                require(set(frame) == {'name','rect','pivot'}, 'unsupported decoration frame fields')
                x0,y0,fw,fh = frame['rect']
                require((fw,fh) == (w,h) and frame['pivot'] == [w//2,h] and 0 <= x0 <= image['width']-w and 0 <= y0 <= image['height']-h, 'decoration frames need a common bottom-centered canvas')
                from asset_cache import sprite_columns
                data = sprite_columns(image,frame['rect'])
                require(any(data),'decoration frame cannot be empty')
                pixels.append(data)
            total += w*h*len(frames)
            require(total <= 6*1024*1024, 'decoration image bank exceeds 6 MiB')
            lookup[key] = len(resources)
            resources.append(struct.pack('<6H',w,h,directions,count,len(sequence),int(loop))+b''.join(struct.pack('<HH',*s) for s in sequence)+b''.join(pixels))
        angle = thing.get('angle',0)
        require(type(angle) is int and 0 <= angle < 360,'invalid decoration angle')
        records.append(struct.pack('<hhh4H2B',x,y,z,radius,height,lookup[key],0,((90-angle)*256//360)&255,0))
    require(1 <= len(records) <= (256 if wide else 64) and 1 <= len(resources) <= len(records),'invalid decoration counts')
    return b'SSADECO1'+struct.pack('<HH',len(records),len(resources))+b''.join(resources)+b''.join(records)
