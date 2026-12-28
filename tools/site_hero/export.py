"""Export complete frozen worlds for the live Three.js homepage.

Uses an existing native Release build and the user's local ROM. Only the isolated
export executable advances the authored encounter. No audio, saves or profile I/O.
Surface stains, edge stains, water detail, sprite poses and shadows come from the
native renderer's own assets/samplers. Web geometry is never camera-clipped.
"""
from pathlib import Path
import argparse, hashlib, json, math, struct, subprocess
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SCENES = [('herkat', 0), ('compound', 3), ('fort', 10)]
u16 = lambda b, n: struct.unpack_from('<H', b, n)[0]
s16 = lambda b, n: struct.unpack_from('<h', b, n)[0]
u32 = lambda b, n: struct.unpack_from('<I', b, n)[0]

def frozen_walls(model, raw, textures):
    """Directed native wall spans, same mapping as export_site_levels.py.

    Read live sector heights AND live side bindings after the encounter ticks,
    rather than assuming every door is closed or every door is open.
    """
    family = model['viewer']['texture_family']
    lookup = {t['name'].lower().split('\0')[0]: t for t in textures if t['family'] == family}
    bindings = []
    for i in range(u16(raw, 8)):
        at = u32(raw, 0x20)+16*i
        bindings.append(lookup.get(raw[at:at+8].split(b'\0')[0].decode('ascii').lower()))
    walls = []
    for line in model['lines']:
        at = u32(raw, 0x38)+line['id']*40
        flags = u16(raw, at+26)
        for direction in range(2 if flags & 4 else 1):
            a, b = (model['vertices'][line[k]] for k in ('a', 'b'))
            if direction: a, b = b, a
            length = math.dist(a, b)
            if length <= 1e-7: continue
            side = u32(raw, 0x34)+12*u16(raw, at+8+2*direction)
            sec = u32(raw, 0x24)+20*u16(raw, at+12+2*direction)
            ff, fc = s16(raw, sec), s16(raw, sec+2)
            along, offset = s16(raw, side), s16(raw, side+2)
            def image(layer):
                n = u16(raw, side+4+2*layer)
                return None if n == 65535 else bindings[n]
            def emit(layer, low, high, origin):
                if high <= low: return
                im = image(layer)
                w, h = (im['width'], im['height']) if im else (1, 1)
                u0, u1 = along/(2*w), (along+length)/(2*w)
                v0, v1 = 1-(origin+offset-low)/(2*h), 1-(origin+offset-high)/(2*h)
                walls.append({'texture': im['path'] if im else None,
                              'positions':[a[0],low,-a[1],b[0],low,-b[1],b[0],high,-b[1],a[0],high,-a[1]],
                              'uvs':[u0,v0,u1,v0,u1,v1,u0,v1]})
            if not flags & 4:
                im = image(1)
                emit(1, ff, fc, ff+im['height']*2 if flags & 16 and im else fc)
            else:
                back = u32(raw, 0x24)+20*u16(raw, at+12+2*(direction ^ 1))
                bf, bc = s16(raw, back), s16(raw, back+2)
                if bc < fc:
                    im = image(0)
                    origin = fc if flags & 8 or not u16(raw, at+36) else bc+(im['height']*2 if im else 0)
                    emit(0, max(bc, ff), fc, origin)
                if bf > ff: emit(2, ff, min(bf, fc), bf)
    return walls

def pack_images(directory, output, stem, images):
    """Power-of-two atlases with four extruded pixels around every image.

    Floors use their native world-anchored UVs. No texture repetition/stamp boxes
    are introduced by packing. Sprites retain transparent edges and exact pixels.
    """
    atlas_size, gutter = 2048, 4
    records, atlases = {}, []
    current = Image.new('RGBA', (atlas_size, atlas_size))
    x = y = row = 0
    def finish():
        if not (x or y or row): return
        name = f'{stem}-{len(atlases)}.png'
        current.save(output/name, optimize=True)
        atlases.append(f'assets/hero/{name}')
    for key, (w, h) in sorted(images.items(), key=lambda item: (-item[1][1], item[0])):
        if key in ('sky', 'weapon'):
            im = Image.frombytes('RGBA', (w, h), (directory/f'{key}.rgba').read_bytes())
            name = f'{stem}-{key}.png'; im.save(output/name, optimize=True)
            records[key] = {'path':f'assets/hero/{name}', 'size':[w,h]}
            continue
        assert w+2*gutter <= atlas_size and h+2*gutter <= atlas_size
        if x+w+2*gutter > atlas_size: x = 0; y += row; row = 0
        if y+h+2*gutter > atlas_size:
            finish(); current = Image.new('RGBA', (atlas_size, atlas_size)); x = y = row = 0
        im = Image.frombytes('RGBA', (w, h), (directory/f'{key}.rgba').read_bytes())
        xx, yy = x+gutter, y+gutter
        current.paste(im, (xx, yy))
        for box, dest, size in [((0,0,1,h),(x,yy),(gutter,h)),((w-1,0,w,h),(xx+w,yy),(gutter,h)),
                                 ((0,0,w,1),(xx,y),(w,gutter)),((0,h-1,w,h),(xx,yy+h),(w,gutter))]:
            current.paste(im.crop(box).resize(size),dest)
        # Corners matter when hardware bilinear/mipmap taps cross both axes.
        for sx, sy, dx, dy in [(0,0,x,y),(w-1,0,xx+w,y),(0,h-1,x,yy+h),(w-1,h-1,xx+w,yy+h)]:
            current.paste(im.crop((sx,sy,sx+1,sy+1)).resize((gutter,gutter)),(dx,dy))
        records[key] = {'atlas':len(atlases),'rect':[xx,yy,w,h],'size':[w,h]}
        x += w+2*gutter; row = max(row,h+2*gutter)
    finish()
    # Atlas placement must be lossless, including transparent sprite edges.
    for key, record in records.items():
        if 'atlas' not in record: continue
        x,y,w,h = record['rect']
        with Image.open(output/Path(atlases[record['atlas']]).name) as packed:
            assert packed.crop((x,y,x+w,y+h)).tobytes() == (directory/f'{key}.rgba').read_bytes(), key
    return records, atlases

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exporter', required=True, type=Path)
    parser.add_argument('--rom', required=True, type=Path)
    parser.add_argument('--evidence', required=True, type=Path)
    args = parser.parse_args()
    assert hashlib.sha1(args.rom.read_bytes()).hexdigest() == '4ff48d8c18b70a5184758f1917343ae85a70858e'
    output = ROOT/'site/assets/hero'; output.mkdir(parents=True,exist_ok=True)
    textures = json.loads((ROOT/'site/assets/textures/manifest.json').read_text())['textures']
    report = []
    for index, (name, level) in enumerate(SCENES):
        directory = args.evidence.resolve()/name; directory.mkdir(parents=True,exist_ok=True)
        model = json.loads((ROOT/f'site/data/level-{level+1:02}.json').read_text())
        bounds = []
        for s in model['sectors']:
            vertices = [p for loop in s['mesh_loops'] for p in loop]
            if not vertices: continue
            xmin,ymin = [math.floor(min(p[k] for p in vertices)/2)*2 for k in range(2)]
            span = [max(p[k] for p in vertices)-v for k,v in enumerate((xmin,ymin))]
            step = max(2,math.ceil(max(span)/1024))
            w,h = [max(1,math.ceil(v/step)) for v in span]
            bounds.append(f"{s['id']} {xmin} {ymin} {w} {h} {step}\n")
        (directory/'bounds.txt').write_text(''.join(bounds))
        result = subprocess.run([str(args.exporter.resolve()),str(args.rom.resolve()),str(index),str(directory),str(directory/'bounds.txt')],capture_output=True)
        (directory/'export.log').write_bytes(result.stdout+result.stderr)
        if result.returncode: raise RuntimeError((result.stdout+result.stderr).decode(errors='replace'))
        data = json.loads((directory/'state.json').read_text())
        images = json.loads((directory/'images.json').read_text())
        # Keep small billboard textures separate from large surfaces so sprite
        # mip taps cannot sample neighbouring floor colors.
        data['images'], data['atlases'] = {}, []
        for kind, group in [('actors',{k:v for k,v in images.items() if not k.startswith('s') or k.startswith('shadow')}),
                            ('surfaces',{k:v for k,v in images.items() if k.startswith('s') and not k.startswith('shadow') and k!='sky'})]:
            records, atlases = pack_images(directory,output,f'{name}-{kind}',group)
            for record in records.values():
                if 'atlas' in record: record['atlas'] += len(data['atlases'])
            data['images'].update(records);data['atlases'] += atlases
        # Sky is deliberately standalone, not a packed/reprojected background.
        if 'sky' not in data['images']:
            records,_ = pack_images(directory,output,f'{name}-actors',{'sky':images['sky']});data['images'].update(records)
        raw = (directory/'map.bin').read_bytes()
        data['walls'] = frozen_walls(model,raw,textures)
        for surface in data['surfaces']: surface['loops'] = model['sectors'][surface['sector']]['mesh_loops']
        data['openSky'] = [{'loops':s['mesh_loops'],'height':s16(raw,u32(raw,0x24)+20*s['id']+2),'floor':s16(raw,u32(raw,0x24)+20*s['id'])}
                           for s in model['sectors'] if not raw[u32(raw,0x24)+20*s['id']+11]]
        originals = [m for m in model['markers'] if m['origin']=='map' and m['entity_type']==225]
        exported = [a for a in data['actors'] if a['type']==225]
        assert len(originals)==len(exported)==data['pickups']
        assert sorted((m['x'],m['y'],m['animation']) for m in originals)==sorted((a['position'][0],a['position'][1],a['animation']) for a in exported)
        for wall in data['walls']:
            if wall['texture']: assert (ROOT/'site'/wall['texture']).is_file()
        path = output/f'{name}.json';path.write_text(json.dumps(data,separators=(',',':'),allow_nan=False)+'\n')
        report.append({'scene':name,'tick':data['tick'],'checksum':data['checksum'],'actors':len(data['actors']),
                       'pickups':data['pickups'],'surfaces':len(data['surfaces']),'walls':len(data['walls']),
                       'atlases':len(data['atlases']),'json_sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
        print(json.dumps(report[-1]),flush=True)
    (args.evidence/'validation.json').write_text(json.dumps(report,indent=2)+'\n')

if __name__=='__main__':main()
