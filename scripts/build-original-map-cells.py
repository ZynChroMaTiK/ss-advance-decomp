"""Reproduce index-only convex partition recipes from the user's pinned ROM.

Development tool: Shapely 2.1+ is needed here, never by the distributed backend.
No coordinates, textures, ROM streams or executable code enter the recipe.
"""
from collections import defaultdict
from pathlib import Path
import argparse,hashlib,json,struct,sys,zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'build/original-map-deps'),str(ROOT/'editors/slade-ssa/backend')]
import original_maps
import shapely
from shapely.geometry import LineString
from shapely.geometry.polygon import orient
from shapely.ops import polygonize, unary_union


def convex_cells(region):
    if abs(region.area-region.convex_hull.area)<1e-7:
        return [region.convex_hull]
    parts=list(shapely.constrained_delaunay_triangles(region).geoms)
    # Keep the recipe deterministic. Prefer the longest removable diagonal,
    # then the first two cells in triangulation order.
    while True:
        adjacent=defaultdict(list)
        for i,part in enumerate(parts):
            ring=list(part.exterior.coords)
            for a,b in zip(ring,ring[1:]):
                adjacent[tuple(sorted((a,b)))].append(i)
        best=None
        for (a,b),pair in adjacent.items():
            if len(pair)!=2:continue
            i,j=pair
            key=((a[0]-b[0])**2+(a[1]-b[1])**2,-i,-j)
            if best and key<=best[0]:continue
            merged=parts[i].union(parts[j]).convex_hull
            if abs(merged.area-parts[i].area-parts[j].area)<1e-7:
                best=key,i,j,merged
        if best is None:return parts
        _,i,j,merged=best
        parts[i]=merged
        parts.pop(j)


def original_cells(points,owners,lines):
    # A line separates sectors only when its two sides have different owners.
    borders=defaultdict(list)
    for a,b,front,back in lines:
        if back!=65535 and owners[front]==owners[back]:continue
        borders[owners[front]].append((points[a],points[b]))
        if back!=65535:borders[owners[back]].append((points[b],points[a]))
    for sector,edges in sorted(borders.items()):
        for region in polygonize(unary_union([LineString(e) for e in edges])):
            # Polygonization also returns the interiors of holes. Use the
            # directed sector boundary to discard those faces.
            x,y=region.representative_point().coords[0]
            winding=0
            for (ax,ay),(bx,by) in edges:
                cross=(bx-ax)*(y-ay)-(by-ay)*(x-ax)
                if ay<=y<by and cross>0:winding+=1
                if by<=y<ay and cross<0:winding-=1
            if not winding:continue
            for cell in convex_cells(region):
                coords=list(orient(cell,sign=-1).exterior.coords)[:-1]
                assert all(x.is_integer() and y.is_integer() for x,y in coords)
                yield sector,[(int(x),int(y)) for x,y in coords]


def build(rom):
    result={'format':'ssa.original-map-cells','version':1,'romSha256':original_maps.SHA256,'maps':[]}
    for index in range(16):
        offset=struct.unpack_from('<I',rom,original_maps.TABLE+index*4)[0]-0x8000000
        raw,_=original_maps.decode_lz77(rom[offset:]);r=original_maps.records(raw)
        points=[struct.unpack('<hh',v) for v in r['vertices']];lookup={}
        for i,p in enumerate(points):lookup.setdefault(p,i)
        owners=[struct.unpack_from('<H',row,10)[0] for row in r['sides']]
        lines=[]
        for row in r['lines']:
            a,b=struct.unpack_from('<HH',row);front,back=struct.unpack_from('<HH',row,8);flags=struct.unpack_from('<H',row,26)[0]
            lines.append((a,b,front,back if flags&4 else 65535))
        repairs=[]
        if index==1:
            # Pinned source defect: line560 is the missing closing edge of85,
            # but its front side names84 and dangles from that closed boundary.
            # Both sectors have identical physical heights and flat selectors.
            side=lines[560][2]
            assert owners[side]==84 and owners[lines[560][3]]==87
            assert r['sectors'][84][:4]==r['sectors'][85][:4] and r['sectors'][84][10:12]==r['sectors'][85][10:12]
            owners[side]=85
            repairs=[dict(line=560,side=side,fromSector=84,toSector=85,
                reason='Original side owner leaves sector85 open and an orphan edge in84; reassignment closes both boundaries without moving any wall.')]
        parts=list(original_cells(points,owners,lines))
        missing=sorted(set(range(len(r['sectors'])))-{s for s,p in parts})
        assert not missing,('original sectors without bounded cells',index,missing)
        assert all(p in lookup for s,poly in parts for p in poly),('new coordinate',index)
        cells=[[s,[lookup[p] for p in poly]] for s,poly in parts]
        result['maps'].append({'decodedSha256':hashlib.sha256(raw).hexdigest(),'cells':cells,'unboundedSectors':missing,'sideSectorRepairs':repairs})
        print(index,len(cells),'cells',flush=True)
    return zlib.compress(json.dumps(result,separators=(',',':')).encode(),9)


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--rom',type=Path,default=ROOT/'orig/SSA.gba')
    parser.add_argument('--output',type=Path,default=ROOT/'editors/slade-ssa/backend/original-map-cells.bin.z');args=parser.parse_args()
    data=build(original_maps.read_rom(args.rom));args.output.write_bytes(data)
    print('Wrote',len(data),'bytes:',args.output)
