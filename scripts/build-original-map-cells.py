"""Reproduce index-only convex partition recipes from the user's pinned ROM.

Development tool: Shapely 2.1+ is needed here, never by the distributed backend.
No coordinates, textures, ROM streams or executable code enter the recipe.
"""
from pathlib import Path
import argparse,hashlib,importlib.util,json,struct,sys,zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'build/original-map-deps'),str(ROOT/'editors/slade-ssa/backend')]
import original_maps


def build(rom):
    path=ROOT/'editors/slade-ssa/examples/doom-shareware/geometry.py'
    spec=importlib.util.spec_from_file_location('original_convex_recipe_builder',path)
    module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    result={'format':'ssa.original-map-cells','version':1,'romSha256':original_maps.SHA256,'maps':[]}
    for index in range(16):
        offset=struct.unpack_from('<I',rom,original_maps.TABLE+index*4)[0]-0x8000000
        raw,_=original_maps.decode_lz77(rom[offset:]);r=original_maps.records(raw)
        points=[struct.unpack('<hh',v) for v in r['vertices']];lookup={}
        for i,p in enumerate(points):lookup.setdefault(p,i)
        names=[t[:8] for t in r['textures']]
        name=lambda i:b'-' if i==65535 else names[i]
        sides=[];lines=[]
        for row in r['sides']:
            x,y,up,mid,low,sec=struct.unpack('<hh4H',row);sides.append((x,y,name(up),name(low),name(mid),sec))
        for row in r['lines']:
            a,b=struct.unpack_from('<HH',row);front,back=struct.unpack_from('<HH',row,8);flags=struct.unpack_from('<H',row,26)[0]
            lines.append((a,b,flags,0,0,front,back if flags&4 else 65535))
        repairs=[]
        if index==1:
            # Pinned source defect: line560 is the missing closing edge of85,
            # but its front side names84 and dangles from that closed boundary.
            # Both sectors have identical physical heights and flat selectors.
            side=lines[560][5]
            assert sides[side][-1]==84 and sides[lines[560][6]][-1]==87
            assert r['sectors'][84][:4]==r['sectors'][85][:4] and r['sectors'][84][10:12]==r['sectors'][85][10:12]
            sides[side]=(*sides[side][:-1],85)
            repairs=[dict(line=560,side=side,fromSector=84,toSector=85,
                reason='Original side owner leaves sector85 open and an orphan edge in84; reassignment closes both boundaries without moving any wall.')]
        parts=module.cells({'vertexes':points,'sidedefs':sides,'linedefs':lines})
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
