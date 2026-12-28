"""Fixed semantic-ink decal sheets, shared by every renderer.

Defaults are exported by ssa_decal_assets_check, not reconstructed from screenshots.
Index0 is clear; dry1 is shade. Water1/2/3 are white/light surface/base surface.
"""
from pathlib import Path
import zlib
from png_profile import require

SHEETS = [(f'decal/stains-{bank}',512,512,1) for bank in range(4)] + [
    ('decal/floor/edges',256,256,1), ('decal/ceiling/edges',256,256,1),
    ('decal/water/glints',32,8,3), ('decal/water/ripples',192,288,3),
    ('decal/water/shore',1024,512,3)]

def catalog():
    raw=zlib.decompress(Path(__file__).with_name('decal_defaults.bin.z').read_bytes())
    require(len(raw)==sum(w*h for _,w,h,_ in SHEETS),'invalid bundled decal defaults')
    result={};at=0
    for i,(key,w,h,inks) in enumerate(SHEETS):
        palette=[0x7c1f,0x4210]+[0]*254 if inks==1 else [0x7c1f,0x7fff,0x7f10,0x7100]+[0]*252
        result[key]=dict(kind=5,a=i if i<4 else i+4,b=0,width=w,height=h,pixels=raw[at:at+w*h],
                         palette=palette,layout='decal',masked=True,max_ink=inks)
        at+=w*h
    return result

def validate(im,pixels):
    require(max(pixels)<=im['max_ink'],'decal uses an undefined semantic ink')
    if im['a']<8:
        require(not any(pixels[y*im['width']+x] for y in range(128) for x in range(128)),
                'decal stain tile0 must remain empty')
        require(not any(pixels[y*512+x] for y in range(384,512) for x in range(384,512)),
                'decal stain padding cell must remain empty')

LEGACY_STAIN_CELLS = (0,9,23,16,5,46,45,43,39,31,27,21,13,47,48)

def normalize_source(im, source):
    """Read old editable sheets without modifying their saved source PNGs."""
    if im['kind']==5 and im['a'] in (8,9) and (source['width'],source['height'])==(256,128):
        require(max(source['pixels'])<=1, 'decal uses an undefined semantic ink')
        rows=[source['pixels'][y*256:(y+1)*256] for y in range(128)]
        return dict(source,height=256,pixels=b''.join(row*2 for row in rows))
    if im['kind']!=5 or im['a']>=8 or (source['width'],source['height'])!=(896,896):
        return source
    old=source['pixels']
    require(max(old)<=1, 'decal uses an undefined semantic ink')
    require(not any(old[y*896+x] for y in range(128) for x in range(128)),
            'decal stain tile0 must remain empty')
    pixels=bytearray(512*512)
    for tile,cell in enumerate(LEGACY_STAIN_CELLS):
        for y in range(128):
            at=(tile//4*128+y)*512+tile%4*128
            start=(cell//7*128+y)*896+cell%7*128
            pixels[at:at+128]=old[start:start+128]
    return dict(source,width=512,height=512,pixels=bytes(pixels))

def canonical_target(key):
    """Shared spelling wins, then legacy floor, then legacy ceiling artwork."""
    if key.startswith('decal/floor/stains-'):
        return key.replace('decal/floor/', 'decal/'), 1
    if key.startswith('decal/ceiling/stains-'):
        return key.replace('decal/ceiling/', 'decal/'), 0
    return key, 2
