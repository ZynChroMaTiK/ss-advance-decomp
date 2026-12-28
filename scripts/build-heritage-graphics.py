"""Prepare art-edit plates and compile the locally authored Heritage graphics pack.

The image generator supplies the artwork. This script only arranges references,
extracts the approved plates, converts to the required palettes and builds mips.
It never generates detail/noise or retouches original artwork algorithmically.
Dry stain sheets use the engine's exported procedural defaults directly.
"""
from pathlib import Path
import argparse, collections, hashlib, json, math, struct, sys, subprocess, io, zipfile
import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'editors/slade-ssa/backend'))
import base_graphics as gfx, base_textures, ssa_tool as tool
from png_profile import encode, palette_bytes
import runtime_mod, source_mod

ART = ROOT / 'assets/heritage-graphics'
WORK = ROOT / 'build/heritage-graphics'
ROM = ROOT / 'orig/SSA.gba'

# These are intentionally left to the engine's original assets. At GBA sizes,
# the original hand-pixelled glyphs read better than atlas-generated lettering.
BOINK = {f'sprite/{i:03}' for i in (140, 141, *range(144, 235), 247, 248, 249, 250, 256, 257, 263, 264)}
EXCLUDED = dict.fromkeys(('menu/00', 'menu/02', 'menu/03'), 'original background/grid')
EXCLUDED.update(dict.fromkeys(('menu/06', 'menu/07'), 'original menu/text font'))
EXCLUDED.update({f'sprite/{i:03}': 'original HUD lettering/digits'
                 for i in (*range(77, 80), *range(110, 265)) if f'sprite/{i:03}' not in BOINK})
EXCLUDED.update(dict.fromkeys(('sprite/289','sprite/298'), 'original crosshairs, untargeted and targeted'))
EXCLUDED.update({f'sprite/{i:03}': 'original Classic HUD panels, icons and meters'
                 for i in range(63,110)})

# Reviewed ROM material families. Other numbered textures may be different
# motifs, switches, panels or animation frames and must not be light-mapped.
WALL_LIGHTING_GROUPS = {
    'egypt': [tuple(range(n,n+3)) for n in
        (4,7,10,17,22,25,28,31,36,40,46,49,52,55,60,65,68,71,74,77,80,83,86,89,92,96)]
        + [(20,21),(34,35)],
    'rome': [tuple(range(n,n+3)) for n in
        (0,8,12,15,18,24,27,30,33,36,40,43,46,49,52,55,58,65,68,71,76,81,84,87,90,93,96,99,102,105,108,112,115,118)],
}


# These are separate diagonal-shadow versions of the medium-light material,
# not additional uniform brightness levels. Preserve their ROM texel lightmaps.
# These three Egyptian families also change glyph/figure content. Match their
# exposure independently, never replace their motifs with the first member.
WALL_DISTINCT_VARIANT_ART = {'egypt': {25,68,96}, 'rome': set()}
WALL_DIAGONAL_SHADOWS = {'egypt': (61,63,64), 'rome': (77,79,80)}
WALL_INTERNAL_SHADING = {
    'egypt': (4,16,17,28,31,36,39,40,43,46,49,52,55,60,71,74,77,92,99,100),
    'rome': (8,12,23,24,27,30,33,36,58,61,62,65,68,71,76,81,84,87,90,93,96,99,102,105,108,118),
}

def row_lighting_profile(rgb):
    # A three-world-texel filter retains ledge/step bands and broad gradients
    # while excluding single-texel material noise. No new shading is invented.
    values=(rgb @ np.array([.2126,.7152,.0722])).mean(axis=1)
    return np.convolve(np.pad(values,(1,1),mode='edge'),[.25,.5,.25],mode='valid')

def original_internal_shading(pixels,im):
    rgb=np.asarray(rgba(dict(im,pixels=pixels)).convert('RGB'),dtype=float)
    original=np.asarray(rgba(im).convert('RGB'),dtype=float)
    source=row_lighting_profile(original)
    current=row_lighting_profile(rgb)
    # Preserve this material's overall exposure; recover the original relative
    # light within it. Derive each variant afterwards from this lit material.
    desired=source*(current.mean()/max(source.mean(),1))
    gain=np.clip(desired/np.maximum(current,1),.2,3)
    shaded=Image.fromarray(np.clip(np.rint(rgb*gain[:,None,None]),0,255).astype(np.uint8))
    return indexed(shaded,im)


def original_shadow_ratio(base,shadow):
    palette=np.frombuffer(palette_bytes(base['palette']),dtype=np.uint8).reshape(256,3).astype(float)
    luminance=palette @ np.array([.2126,.7152,.0722])
    a=luminance[np.frombuffer(base['pixels'],dtype=np.uint8)].reshape(base['height'],base['width'])
    b=luminance[np.frombuffer(shadow['pixels'],dtype=np.uint8)].reshape(shadow['height'],shadow['width'])
    return np.clip(b/np.maximum(a,1),0,1.2)

def wall_luminance(pixels,im):
    palette=np.frombuffer(palette_bytes(im['palette']),dtype=np.uint8).reshape(256,3).astype(float)
    return float((palette[np.frombuffer(pixels,dtype=np.uint8)] @ np.array([.2126,.7152,.0722])).mean())


def rgba(im):
    p = np.frombuffer(im['pixels'], dtype=np.uint8).reshape(im['height'], im['width'])
    pal = np.frombuffer(palette_bytes(im['palette']), dtype=np.uint8).reshape(256, 3)
    alpha = np.where(p == 0, 0, 255).astype(np.uint8) if im.get('masked') else np.full(p.shape, 255, dtype=np.uint8)
    return Image.fromarray(np.dstack([pal[p], alpha]))

def prepare():
    ART.mkdir(parents=True, exist_ok=True)
    (ART / 'references').mkdir(exist_ok=True)
    (ART / 'generated').mkdir(exist_ok=True)
    data = base_textures.read_rom(ROM)
    cat = gfx.catalog(data)
    derivatives = {}
    actor_names = {}
    for key in cat:
        if key.startswith('actor/'):
            r,f = map(int,key.split('/')[1:]); table=struct.unpack_from('<I',data,0x449d2c+r*12)[0]-0x8000000
            actor_names[struct.unpack_from('<I',data,table+f*4)[0]]=key
    for key, im in cat.items():
        parts = key.split('/')
        if parts[0] == 'wall' and parts[-1] != '0':
            derivatives[key] = '/'.join(parts[:-1] + ['0'])
        if parts[0] == 'actor':
            resource, frame = map(int, parts[1:])
            table, _, directions, flags = struct.unpack_from('<IIHH', data, 0x449d2c + resource * 12)
            count = struct.unpack_from('<I', data, table - 0x8000000)[0]
            block = (count // directions // flags.bit_count()) * directions
            if block and block < frame <= block * flags.bit_count():
                ptr=struct.unpack_from('<I',data,table-0x8000000+4*((frame-1)%block+1))[0]
                base = actor_names[ptr]
                if base in cat: derivatives[key] = base
    # Group complete animation sets together; derive only actual ROM mips.
    groups = collections.defaultdict(list)
    for key, im in cat.items():
        if key in derivatives: continue
        kind = key.split('/')[0]
        if kind == 'wall': group = '/'.join(key.split('/')[:2])
        elif kind == 'actor': group = 'actors'
        elif kind == 'sprite': group = 'weapons' if im['a'] < 63 else 'hud'
        elif kind == 'sky': group = 'skies'
        else: group = 'presentation'
        groups[group].append(key)
    plates = []
    for group, keys in groups.items():
        # Shelf packing in native pixels, generous neutral gutters, then 2x for art editing.
        pages = []; placements = []; x=y=8; rowh=0
        width, height = (768, 512) if group == 'skies' else (768, 768)
        for key in keys:
            im = cat[key]; w,h = im['width'],im['height']
            if x+w+8 > width: x=8; y += rowh+12; rowh=0
            if y+h+8 > height:
                pages.append(placements); placements=[]; x=y=8; rowh=0
            placements.append(dict(key=key, box=[x,y,x+w,y+h])); x += w+12; rowh=max(rowh,h)
        if placements: pages.append(placements)
        for n, entries in enumerate(pages):
            name = group.replace('/','-') + f'-{n+1:02}'
            canvas = Image.new('RGB', (width,height), (48,48,48))
            for e in entries:
                im = rgba(cat[e['key']]); canvas.paste(im,e['box'][:2],im)
            canvas.resize((width*2,height*2), Image.Resampling.NEAREST).save(ART/'references'/f'{name}.png')
            plates.append(dict(name=name, size=[width,height], entries=entries))
    manifest = dict(format='ssa.heritage-artwork', version=1, romSHA256=hashlib.sha256(data).hexdigest(),
                    plates=plates, derivatives=derivatives, totalTargets=len(cat))
    (ART/'plates.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(dict(plates=[dict(name=p['name'],images=len(p['entries'])) for p in plates],
                         directlyAuthored=sum(len(p['entries']) for p in plates), mips=len(derivatives)),indent=2))

def indexed(image, im):
    """Exact palette conversion, with the original coverage/part mask retained."""
    original=np.frombuffer(im['pixels'],dtype=np.uint8).reshape(im['height'],im['width'])
    colors=np.frombuffer(palette_bytes(im['palette']),dtype=np.uint8).reshape(256,3)
    # Keep UI color variants and the Egypt/Rome actor palette remaps consistent.
    allowed=np.array(im['allowed_indices']) if 'allowed_indices' in im else np.unique(original) if im.get('masked') or im['layout']=='font' else np.arange(256)
    if im.get('masked'): allowed=allowed[allowed!=0]
    if not len(allowed):return im['pixels']
    rgb=np.array(image.convert('RGB').resize((im['width'],im['height']),Image.Resampling.LANCZOS))
    values,inverse=np.unique(rgb.reshape(-1,3),axis=0,return_inverse=True)
    mapped=np.empty(len(values),dtype=np.uint8)
    palette=colors[allowed].astype(np.int32)
    for start in range(0,len(values),4096):
        diff=values[start:start+4096,None,:].astype(np.int32)-palette[None,:,:]
        distance=(diff*diff*np.array([2,3,2])).sum(axis=2)
        mapped[start:start+4096]=allowed[distance.argmin(axis=1)]
    pixels=mapped[inverse].reshape(original.shape)
    if im.get('masked'):pixels[original==0]=0
    if im['kind']==3:
        # The sky sampler extends the outer rows. Extrude a single palette texel
        # along those rows rather than extending cloud/ground edge fragments.
        for y in (0,im['height']-1):
            values,counts=np.unique(pixels[y],return_counts=True);pixels[y,:]=values[counts.argmax()]
    if im['layout']=='sprite':
        # OAM pieces sometimes reference the same physical tile more than once.
        aliases={}; w=im['width']
        for x,y,pw,ph,t in im['parts']:
            for yy in range(ph):
                for xx in range(pw):
                    at=t*64+((yy//8)*(pw//8)+xx//8)*64+(yy%8)*8+xx%8
                    aliases.setdefault(at,[]).append((y-im['top']+yy,x-im['left']+xx))
        for positions in aliases.values():
            v=pixels[positions[0]]
            for p in positions[1:]:pixels[p]=v
    return pixels.tobytes()

def wall_rect(image, rect):
    """Exclude gray atlas gutters at the reviewed fractional cell boundaries.

    Generated plates can shift a boundary a few output pixels. Restrict detection
    to a narrow perimeter and require mostly neutral dark gutter, not stone.
    Crop the residual2..4 output-pixel perimeter left by atlas edge strokes,
    not just the gray gutter. Otherwise resampling bakes that bright/dark rim
    into the repeated native texels. Internal architectural trims are retained.
    """
    a=np.asarray(image.crop(rect))[:,:,:3].astype(np.int16)
    gutter=(a.max(axis=2)<90) & ((a.max(axis=2)-a.min(axis=2))<20)
    h,w=gutter.shape;left=top=0;right=w;bottom=h
    limit_x=min(8,max(1,w//8));limit_y=min(8,max(1,h//8))
    while left<limit_x and gutter[:,left].mean()>.6:left+=1
    while w-right<limit_x and gutter[:,right-1].mean()>.6:right-=1
    while top<limit_y and gutter[top].mean()>.6:top+=1
    while h-bottom<limit_y and gutter[bottom-1].mean()>.6:bottom-=1
    gx=min(4,max(2,w//60));gy=min(4,max(2,h//60))
    return (rect[0]+left+gx,rect[1]+top+gy,rect[0]+right-gx,rect[1]+bottom-gy)

def decal_indexed(image, im):
    """Quantize authored ink sheets; preserve connection ports and bank coverage."""
    w,h=im['width'],im['height'];id=im['a']
    if id<10:
        # Dry stains now use the shared baked deposits: each shape and bank
        # has independent warped detail and exact joining ports. Applying the
        # old contact-sheet stencil would restore its repeated interior motifs.
        # This also preserves shared noise, empty cells and wall-edge stains.
        return bytes(im['pixels'])
    if id==10:
        # Artwork uses a readable2x2 contact sheet; runtime has four frames in a row.
        result=Image.new('RGB',(32,8))
        for i in range(4):
            box=((i%2)*image.width//2,(i//2)*image.height//2,(i%2+1)*image.width//2,(i//2+1)*image.height//2)
            result.paste(image.crop(box).resize((8,8),Image.Resampling.LANCZOS),(i*8,0))
        image=result
    rgb=np.array(image.convert('RGB').resize((w,h),Image.Resampling.LANCZOS)).astype(np.int32)
    allowed=[0,1] if id<10 else [0,1,2] if id==10 else [0,2,3] if id==11 else [0,1,2,3]
    colors=np.array([[0,0,0],[255,255,255],[132,198,255],[0,66,231]],dtype=np.int32)[allowed]
    pixels=np.array(allowed,dtype=np.uint8)[((rgb[:,:,None,:]-colors)**2).sum(axis=3).argmin(axis=2)]
    original=np.frombuffer(im['pixels'],dtype=np.uint8).reshape(h,w)
    if id in (8,9,12):
        # Preserve declared horizontal joining ports across arbitrary adjacent variants.
        for x in range(0,w,64):pixels[:,x:x+2]=original[:,x:x+2];pixels[:,x+62:x+64]=original[:,x+62:x+64]
        if id==12:
            for y in range(0,h,16):pixels[y]=original[y]
    return pixels.tobytes()

def sky_panorama(family,im):
    # The square edit atlas locks panorama rectangles instead of allowing an
    # image generator's wide-output limit to reframe/stretch each landscape.
    image=Image.open(ART/'generated/revision-0.11.0/atlas.png').convert('RGB')
    y=32 if family=='egypt' else 224
    rect=tuple(round(n*image.width/768) for n in (16,y,656,y+120))
    art=image.crop(rect)
    a=np.asarray(art);neutral=(a.max(axis=2)<90)&((a.max(axis=2)-a.min(axis=2))<8)
    left=top=0;right=art.width;bottom=art.height
    # Remove only actual neutral atlas gutter, at most two output pixels.
    for _ in range(2):
        if neutral[:,left].mean()>.9:left+=1
        if neutral[:,right-1].mean()>.9:right-=1
        if neutral[top].mean()>.9:top+=1
        if neutral[bottom-1].mean()>.9:bottom-=1
    # Reviewed Egypt output spills two partially colored gutter columns into
    # the declared rectangle. Exclude them rather than tile a dark border.
    if family=='egypt':right=min(right,art.width-2)
    return indexed(art.crop((left,top,right,bottom)),im)


def build(partial=False):
    spec=json.loads((ART/'plates.json').read_text());cat=gfx.catalog(base_textures.read_rom(ROM))
    # Resource141's original firing frames contain unrelated color indices.
    # Quantize all three poses/mips using the stable walking Gunrilla ramps.
    gunrilla_indices=sorted(set().union(*(set(im['pixels']) for key,im in cat.items() if key.startswith('actor/025/'))))
    for key,im in cat.items():
        if key.startswith('actor/141/'):im['allowed_indices']=gunrilla_indices
    source=WORK/'source';WORK.mkdir(parents=True,exist_ok=True)
    if not source.exists():
        tool.init(source,'heritage-graphics');gfx.declare_palettes(source,ROM.read_bytes(),tool)
    gfx.declare_palettes(source,ROM.read_bytes(),tool)
    m=tool.manifest(source);m.update(title='Heritage Graphics',release='0.11.1',graphics={})
    results={}; provenance={};missing=[]
    revisions={name:Image.open(ART/'generated'/(name+'.png')).convert('RGB') for name in ('boink-07','gunrilla-07')}
    for plate in spec['plates']:
        path=ART/'generated'/(plate['name']+'.png')
        if plate['name'].startswith('wall-'):
            path=ART/'generated'/'revision-0.10.0'/(plate['name']+'.png')
        if not path.exists():missing.append(plate['name']);continue
        image=Image.open(path).convert('RGB');sx=image.width/plate['size'][0];sy=image.height/plate['size'][1]
        for entry in plate['entries']:
            key=entry['key']
            if key in EXCLUDED:continue
            replacement='boink-07' if key in BOINK else 'gunrilla-07' if key.startswith('actor/141/') else None
            art=revisions[replacement] if replacement else image
            sx=art.width/plate['size'][0];sy=art.height/plate['size'][1]
            box=entry['box'];rect=tuple(round(n*(sx if i%2==0 else sy)) for i,n in enumerate(box))
            if key.startswith('wall/'):
                rect=wall_rect(art,rect)
            # Reviewed output rectangles: the generator shortened the Rome strip
            # and enlarged the final story illustration within their atlas cells.
            if key=='sky/egypt':rect=(16,16,1296,258)
            elif key=='sky/rome':rect=(16,280,1296,469)
            elif plate['name']=='presentation-02' and key=='story/05':rect=(14,14,240,235)
            results[key]=indexed(art.crop(rect),cat[key]);provenance[key]=replacement or ('revision-0.10.0/' if key.startswith('wall/') else '')+plate['name']
    if missing and not partial:raise ValueError('Missing authored plates: '+', '.join(missing))
    # Bake the original lighting variants from each revised bright material.
    # This is palette/light conversion, not separately redrawn shadow artwork:
    # every sibling retains precisely the same cracks, ornament and tile joins.
    for family,indices in WALL_INTERNAL_SHADING.items():
        for index in indices:
            key=f'wall/{family}/{index:03}/0'
            results[key]=original_internal_shading(results[key],cat[key])
            provenance[key]+=' + original internal lighting'
    lighting=[]
    for family,groups in WALL_LIGHTING_GROUPS.items():
        for group in groups:
            keys=[f'wall/{family}/{n:03}/0' for n in group]
            base=keys[0];im=cat[base]
            if base not in results:continue
            lum=wall_luminance(results[base],im)
            original=wall_luminance(im['pixels'],im)
            rgb=np.asarray(rgba(dict(im,pixels=results[base])).convert('RGB'),dtype=float)
            for key in keys[1:]:
                target=cat[key]
                assert (im['width'],im['height'])==(target['width'],target['height']),keys
                ratio=wall_luminance(target['pixels'],target)/original
                assert 0 < ratio < 1, (key,ratio)
                # Indexed palettes are not linear ramps. Correct quantization
                # drift against the requested ROM ratio without adding colors.
                shading_rgb=rgb
                if group[0] in WALL_DISTINCT_VARIANT_ART[family]:
                    own=results[key]
                    shading_rgb=np.asarray(rgba(dict(target,pixels=own)).convert('RGB'),dtype=float)
                    shading_rgb*=lum/max(wall_luminance(own,target),1)
                gain=ratio;best=None;error=float('inf')
                for attempt in range(5):
                    shaded=Image.fromarray(np.clip(np.rint(shading_rgb*gain),0,255).astype(np.uint8))
                    candidate=indexed(shaded,target)
                    measured=wall_luminance(candidate,target)/lum
                    delta=abs(measured-ratio)
                    if delta<error:best=candidate;error=delta
                    if error<.003:break
                    gain*=ratio/max(measured,.001)
                results[key]=best
                provenance[key]=('original exposure with distinct motif, reference ' if group[0] in WALL_DISTINCT_VARIANT_ART[family] else 'original lighting of ')+base
                lighting.append(dict(target=key,base=base,originalRatio=ratio,
                    actualRatio=wall_luminance(results[key],target)/lum))
    (WORK/'lighting.json').write_text(json.dumps(lighting,indent=2)+'\n')
    for family,(base_id,*shadows) in WALL_DIAGONAL_SHADOWS.items():
        base=f'wall/{family}/{base_id:03}/0';im=cat[base]
        rgb=np.asarray(rgba(dict(im,pixels=results[base])).convert('RGB'),dtype=float)
        for shadow_id in shadows:
            key=f'wall/{family}/{shadow_id:03}/0'
            ratio=original_shadow_ratio(im,cat[key])
            shaded=Image.fromarray(np.clip(np.rint(rgb*ratio[:,:,None]),0,255).astype(np.uint8))
            results[key]=indexed(shaded,cat[key])
            provenance[key]='original diagonal lightmap on '+base
    pending=dict(spec['derivatives'])
    while pending:
        progressed=False
        for key,base in list(pending.items()):
            if base not in results:continue
            im=cat[base];image=rgba(dict(im,pixels=results[base])).convert('RGB')
            results[key]=indexed(image,cat[key]);provenance[key]='mip of '+base;del pending[key];progressed=True
        if not progressed:break
    if pending and not partial:raise ValueError('Unresolved mip sources: '+str(pending))
    from png_profile import decode
    for family in ('egypt','rome'):
        key=f'sky/{family}/upper'
        path=ROOT/'assets/sky-extensions'/f'heritage-{family}-upper.png'
        results[key]=decode(path.read_bytes(),cat[key]['palette'])['pixels']
        provenance[key]='sky-extensions/'+path.name
    # Both chapter skies share a continuous, composition-locked painting.
    # Preserve the unused tail of the legacy sampling window; only the visible
    # lower60 and the separate upper60 are authored from this full panorama.
    for family in ('egypt','rome'):
        full=sky_panorama(family,cat[f'sky/{family}'])
        results[f'sky/{family}/upper']=full[:640*60]
        results[f'sky/{family}']=full[640*60:]+results[f'sky/{family}'][640*60:]
        provenance[f'sky/{family}']=provenance[f'sky/{family}/upper']='revision-0.11.0/atlas'
    for key,im in cat.items():
        if im['kind']!=5:continue
        name=key.removeprefix('decal/').replace('/','-')
        if im['a']<4:name='floor-stains-0'
        path=ART/'generated'/'decals'/(name+'.png')
        if not path.exists():raise ValueError('Missing decal artwork: '+str(path))
        results[key]=decal_indexed(Image.open(path),im);provenance[key]='decals/'+name
    coverage=[]
    for key,pixels in results.items():
        im=cat[key];gfx.payload(im,pixels)
        if im.get('masked') and im['kind']!=5:assert all((a==0)==(b==0) for a,b in zip(pixels,im['pixels'])),key+' transparency changed'
        diff=sum(a!=b for a,b in zip(pixels,im['pixels']))
        path='graphics/'+key+'.png'
        tool.write_atomic(source/path,encode(im['width'],im['height'],pixels,im['palette'],im.get('masked',False)))
        m['graphics'][key]=path
        coverage.append(dict(target=key,artwork=provenance[key],changedPixels=diff,pixels=len(pixels)))
    # Remove only our now-excluded generated files, not arbitrary source assets.
    for key in EXCLUDED:
        path=(source/'graphics'/(key+'.png')).resolve()
        path.relative_to((source/'graphics').resolve())
        path.unlink(missing_ok=True)
    # Retire only this builder's duplicate stain files from the generated archive.
    for surface in ('floor','ceiling'):
        for bank in range(4):
            (source/f'graphics/decal/{surface}/stains-{bank}.png').unlink(missing_ok=True)
    tool.save_manifest(source,m)
    summary=dict(totalCatalogue=len(cat),authoredTargets=len(results),changedTargets=sum(x['changedPixels']>0 for x in coverage),
                 release=m['release'],excludedTargets=EXCLUDED,
                 unchangedTargets=[x['target'] for x in coverage if not x['changedPixels']],missingPlates=missing,
                 categories={k:dict(authored=sum(x['target'].startswith(k+'/') for x in coverage),changed=sum(x['target'].startswith(k+'/') and x['changedPixels']>0 for x in coverage)) for k in ('wall','actor','sprite','sky','menu','netricsa','story','decal')})
    (WORK/'coverage.json').write_text(json.dumps(dict(summary=summary,targets=coverage),indent=2)+'\n')
    entries=gfx.compile_overrides(source,ROM,tool)
    runtime=WORK/'heritage-graphics.runtime.zip';tool.write_zip(runtime,runtime_mod.package(entries,'graphics',m['id'],m['release'],m['title'],tool))
    if not partial:
        check=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_overrides_check.exe'),str(ROM),str(runtime)],capture_output=True,text=True,check=True)
        summary['nativeValidation']=check.stdout.strip()
        tool.write_atomic(source/'README.txt',b'Heritage Graphics 0.11.1\nOriginal-palette AI-assisted graphics redraws.\nEnable in Options > Mods, then start an original campaign level.\nEdit PNGs directly in this .gro using SLADE SSA; preserve palettes and sizes.\nAudio, gameplay, animation timing and ROM are unchanged.\nEgypt and Rome skies add60 rows of artwork above the existing60 visible rows, doubling their height without moving the horizon. Upper PNGs are separate editable sky targets.\nWorld wall art follows original material colors with distinct original-ratio bright/medium/dark variants; original internal ledge/step/wall lighting and diagonal lightmaps retained; Classic HUD and crosshair replacements are omitted; artificial texture perimeter rims removed. Both skies follow original landmark/cloud placement and are authored as continuous panoramas, then split into lower and upper banks without a seam blend.\nRed/yellow Boink font redrawn with original glyph masks and spacing; other fonts, green background, animated grid and NETRICSA frame retained. Gunrilla firing poses use walking-frame color ramps.\nIncludes editable floor/ceiling stains and edges plus water glints, ripples and shore waves.\nFloors and ceilings share the same four stain banks, with wider soft shoulders.\nWall-edge decals extend64 world units at their original texel density.\nStains use 15 cells: eight convex/concave corners, four edges, full, empty and noise.\nEnable Surface decals in Graphics to see them. Decal palettes use semantic inks.\nSee coverage.json for exact replacements and exclusions.\nSmall flat-color symbols may remain identical after palette conversion.\nOriginal progress/scores are disabled by the existing engine policy for modified runs.\n')
        tool.write_atomic(source/'coverage.json',(WORK/'coverage.json').read_bytes())
        archive=ROOT/'mods/heritage-graphics.gro';tool.pack(source,archive)
        summary['archiveSHA256']=hashlib.sha256(archive.read_bytes()).hexdigest()
        summary['archiveBytes']=archive.stat().st_size
        (ROOT/'analysis/heritage-graphics-validation.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))

def previews():
    cat=gfx.catalog(base_textures.read_rom(ROM));m=tool.manifest(WORK/'source')
    from png_profile import decode
    keys=['wall/egypt/000/0','wall/egypt/080/0','wall/rome/000/0','wall/rome/035/0',
          'actor/004/0001','actor/008/0001','actor/010/0001','sprite/000','sprite/010',
          'sky/egypt','sky/rome','menu/01','menu/06','menu/07','netricsa/00','story/00']
    sheet=Image.new('RGB',(840,len(keys)*180),(24,26,28));draw=ImageDraw.Draw(sheet)
    for row,key in enumerate(keys):
        im=cat[key];new=decode((WORK/'source'/m['graphics'][key]).read_bytes()) if key in m['graphics'] else im
        draw.text((8,row*180+5),key,fill='white')
        for col,pixels in enumerate([im['pixels'],new['pixels']]):
            tile=rgba(dict(im,pixels=pixels));tile.thumbnail((400,150),Image.Resampling.NEAREST)
            scale=min(400//tile.width,150//tile.height)
            if scale>1:tile=tile.resize((tile.width*scale,tile.height*scale),Image.Resampling.NEAREST)
            sheet.paste(tile,(10+col*420,row*180+25),tile)
    sheet.save(ART/'comparison.png')
    # Repeated native indexed tiles, not artwork edits: inspect actual wrap joins.
    keys=['wall/egypt/043/0','wall/egypt/054/0','wall/egypt/080/0',
          'wall/rome/027/0','wall/rome/065/0','wall/rome/108/0']
    sheet=Image.new('RGB',(840,3*340),(24,26,28));draw=ImageDraw.Draw(sheet)
    for i,key in enumerate(keys):
        im=cat[key];new=decode((WORK/'source'/m['graphics'][key]).read_bytes())
        tile=rgba(dict(im,pixels=new['pixels']));x=(i%2)*420;y=(i//2)*340
        draw.text((x+8,y+5),key+' (3 x 2 repeat)',fill='white')
        repeat=Image.new('RGBA',(tile.width*3,tile.height*2))
        for ty in range(2):
            for tx in range(3):repeat.paste(tile,(tx*tile.width,ty*tile.height))
        repeat.thumbnail((400,300),Image.Resampling.NEAREST)
        sheet.paste(repeat,(x+8,y+25),repeat)
    sheet.save(ART/'tiling-preview.png')
    revision_previews(cat,m)
    lighting_previews(cat,m)
    sky_layout_previews(cat,m)
    decal_previews()

def sky_layout_previews(cat,m):
    from png_profile import decode
    sheet=Image.new('RGB',(1280,1040),(32,32,32));draw=ImageDraw.Draw(sheet)
    for i,family in enumerate(('egypt','rome')):
        ref=Image.open(ART/'generated/revision-0.11.0'/(family+'-reference.png')).convert('RGB')
        upper=decode((WORK/'source'/m['graphics'][f'sky/{family}/upper']).read_bytes())['pixels']
        lower=decode((WORK/'source'/m['graphics'][f'sky/{family}']).read_bytes())['pixels'][:640*60]
        current=rgba(dict(cat[f'sky/{family}'],pixels=upper+lower)).convert('RGB')
        current.save(ART/f'sky-{family}-indexed.png')
        y=i*520;draw.text((4,y),family+' Original + extension',fill='white');sheet.paste(ref,(0,y+20))
        draw.text((4,y+260),family+' Heritage 0.11',fill='white')
        sheet.paste(current.resize((1280,240),Image.Resampling.NEAREST),(0,y+280))
    sheet.save(ART/'sky-layout-comparison.png')


def lighting_previews(cat,m):
    """Show palette-converted variants, with the original and prior pack."""
    from png_profile import decode
    previous=WORK/'heritage-graphics-0.9.0.gro'
    sheet=Image.new('RGB',(960,1120),(24,26,28));draw=ImageDraw.Draw(sheet)
    groups=[('egypt',(10,11,12)),('rome',(84,85,86))]
    with zipfile.ZipFile(previous) as old:
        before=json.loads(old.read('mod.json'))
        for group,(family,indices) in enumerate(groups):
            for row,label in enumerate(('Original','Heritage 0.9','Heritage 0.10')):
                y=(group*3+row)*184
                draw.text((8,y+4),family+' / '+label,fill='white')
                for column,index in enumerate(indices):
                    key=f'wall/{family}/{index:03}/0';im=cat[key]
                    pixels=im['pixels'] if row==0 else decode(old.read(before['graphics'][key]) if row==1 else (WORK/'source'/m['graphics'][key]).read_bytes())['pixels']
                    tile=rgba(dict(im,pixels=pixels));tile.thumbnail((300,150),Image.Resampling.NEAREST)
                    scale=min(300//tile.width,150//tile.height)
                    if scale>1:tile=tile.resize((tile.width*scale,tile.height*scale),Image.Resampling.NEAREST)
                    sheet.paste(tile,(column*320+8,y+24),tile)
    sheet.save(ART/'lighting-comparison.png')
    sheet=Image.new('RGB',(768,620),(24,26,28));draw=ImageDraw.Draw(sheet)
    for row,(family,(base,*shadows)) in enumerate(WALL_DIAGONAL_SHADOWS.items()):
        for column,index in enumerate(shadows):
            key=f'wall/{family}/{index:03}/0';im=cat[key]
            new=decode((WORK/'source'/m['graphics'][key]).read_bytes())['pixels']
            x=column*384;y=row*310
            for side,pixels in enumerate((im['pixels'],new)):
                tile=rgba(dict(im,pixels=pixels)).resize((64,256),Image.Resampling.NEAREST)
                sheet.paste(tile,(x+side*190+8,y+26),tile)
            draw.text((x+8,y+4),key+' original / Heritage',fill='white')
    sheet.save(ART/'diagonal-shadow-comparison.png')
    keys=['wall/egypt/043/0','wall/egypt/016/0','wall/egypt/052/0','wall/egypt/055/0',
          'wall/rome/061/0','wall/rome/062/0','wall/rome/023/0','wall/rome/058/0']
    sheet=Image.new('RGB',(900,len(keys)*150),(24,26,28));draw=ImageDraw.Draw(sheet)
    with zipfile.ZipFile(previous) as old:
        before=json.loads(old.read('mod.json'))
        for row,key in enumerate(keys):
            im=cat[key];draw.text((8,row*150+3),key+'   Original / Heritage 0.9 / Heritage 0.10',fill='white')
            versions=[im['pixels'],decode(old.read(before['graphics'][key]))['pixels'],decode((WORK/'source'/m['graphics'][key]).read_bytes())['pixels']]
            for column,pixels in enumerate(versions):
                tile=rgba(dict(im,pixels=pixels));scale=max(1,min(270//tile.width,120//tile.height))
                tile=tile.resize((tile.width*scale,tile.height*scale),Image.Resampling.NEAREST)
                sheet.paste(tile,(column*300+8,row*150+24),tile)
    sheet.save(ART/'internal-shadow-comparison.png')



def revision_previews(cat,m):
    """Compare actual indexed repetitions, including the repaired material rims."""
    from png_profile import decode
    source=WORK/'source'
    upper=decode((source/m['graphics']['sky/egypt/upper']).read_bytes())['pixels']
    lower=decode((source/m['graphics']['sky/egypt']).read_bytes())['pixels'][:640*60]
    rgba(dict(cat['sky/egypt'],pixels=upper+lower)).convert('RGB').resize((1280,240),Image.Resampling.NEAREST).save(ART/'egypt-sky-preview.png')
    previous=WORK/'heritage-graphics-0.8.0.gro'
    if not previous.exists():return
    keys=['wall/egypt/052/0','wall/egypt/054/0','wall/egypt/056/0',
          'wall/rome/021/0','wall/rome/029/0','wall/rome/035/0']
    sheet=Image.new('RGB',(1040,len(keys)*230),(28,28,28));draw=ImageDraw.Draw(sheet)
    with zipfile.ZipFile(previous) as archive:
        old=json.loads(archive.read('mod.json'))
        for row,key in enumerate(keys):
            sources=(archive.read(old['graphics'][key]),(source/m['graphics'][key]).read_bytes())
            for col,data in enumerate(sources):
                tile=Image.open(io.BytesIO(data)).convert('RGB')
                repeat=Image.new('RGB',(tile.width*3,tile.height*2))
                for y in range(2):
                    for x in range(3):repeat.paste(tile,(x*tile.width,y*tile.height))
                scale=min(500/repeat.width,200/repeat.height)
                repeat=repeat.resize((round(repeat.width*scale),round(repeat.height*scale)),Image.Resampling.NEAREST)
                sheet.paste(repeat,(col*520+8,row*230+25))
                draw.text((col*520+8,row*230+4),('Before' if col==0 else 'After')+' '+key,fill='white')
    sheet.save(ART/'revision-0.10.0-tiling.png')


def decal_previews():
    """Contact sheets of actual indexed assets, never generated preview art."""
    from png_profile import decode
    cat=gfx.catalog(base_textures.read_rom(ROM));m=tool.manifest(WORK/'source')
    sheet=Image.new('RGB',(1040,540),(26,28,30));draw=ImageDraw.Draw(sheet)
    key='decal/stains-0';im=cat[key]
    edited=decode((WORK/'source'/m['graphics'][key]).read_bytes())['pixels']
    for column,pixels in enumerate((im['pixels'],edited)):
        tile=Image.frombytes('L',(512,512),bytes(p*255 for p in pixels)).convert('RGB')
        x=column*520
        draw.text((x+4,4),('Built-in' if column==0 else 'Heritage')+' shared floor/ceiling',fill='white')
        sheet.paste(tile,(x,22))
    sheet.save(ART/'stain-preview.png')
    keys=[key for key,im in cat.items() if im['kind']==5]
    sheet=Image.new('RGB',(840,5*340),(26,28,30));draw=ImageDraw.Draw(sheet)
    for i,key in enumerate(keys):
        im=cat[key];pixels=decode((WORK/'source'/m['graphics'][key]).read_bytes())['pixels']
        tile=rgba(dict(im,pixels=pixels));tile.thumbnail((400,300),Image.Resampling.NEAREST)
        x=i%2*420;y=i//2*340
        draw.text((x+8,y+4),key,fill='white');sheet.paste(tile,(x+8,y+25),tile)
    sheet.save(ART/'decal-preview.png')

if __name__ == '__main__':
    parser=argparse.ArgumentParser();parser.add_argument('command',choices=['prepare','build','partial','previews'])
    args=parser.parse_args()
    if args.command=='prepare':prepare()
    elif args.command=='previews':previews()
    else:build(args.command=='partial')

