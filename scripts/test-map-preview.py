"""Exercise compiled portals, height transitions and split BSPs in the game."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import map_compiler
import map_source
from map_fixtures import corridor,split_layout,polygons,text
from png_profile import encode


def main():
    build=ROOT/'build'; executables=build/'native-windows/Release'
    evidence={'result':'running','profile':'ssa.map-preview/1','checks':[]}
    def run(args):
        result=subprocess.run([str(a) for a in args],cwd=ROOT,capture_output=True,text=True,timeout=120)
        evidence['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':result.stdout+result.stderr})
        if result.returncode: raise RuntimeError(result.stdout+result.stderr)
        print(result.stdout.strip())
    try:
        with tempfile.TemporaryDirectory(prefix='map-validation-',dir=build) as temporary:
            work=Path(temporary);project=work/'project'
            tool.init(project,'maps');tool.new_map(project,'first')
            palette=tool.read_json(project/'definitions/palette/main.palette.json')['colors']
            material=tool.read_json(project/'definitions/material/wall.material.json')
            pixels=bytes(4 if y%16==0 or (x+(8 if y//16%2 else 0))%32==0 else 18+((x//16+y//16)%2)*6 for y in range(64) for x in range(64))
            (project/material['image']).write_bytes(encode(64,64,pixels,palette))
            def compile_source(source,path):
                (project/'maps/first.udmf').write_bytes(map_source.encode_source(text(source)))
                entries=map_compiler.compile_map(project,'maps:map/first',tool);tool.write_zip(path,entries);return entries
            preview=build/'ssa-map-preview.zip';entries=compile_source(corridor(),preview)
            tool.refresh_resources(project)
            tool.pack(project,build/'ssa-map-preview.ssaproj')
            bad_paths=[]
            def bad(name,entry,offset,replacement):
                changed=dict(entries);payload=bytearray(changed[entry]);payload[offset:offset+len(replacement)]=replacement;changed[entry]=bytes(payload)
                if entry=='map.wod':
                    scene=bytearray(changed['scene.bin']);scene[8:40]=hashlib.sha256(changed['map.wod']).digest();changed['scene.bin']=bytes(scene)
                path=work/(name+'.zip');tool.write_zip(path,changed);bad_paths.append(path)
            wod=entries['map.wod']
            sectors,nodes,leaves,segments,sides,lines=[struct.unpack_from('<I',wod,offset)[0] for offset in (36,40,44,48,52,56)]
            bad('wrong-leaf-sector','map.wod',leaves+4,b'\x01\0')
            bad('wrong-segment-side','map.wod',segments+8,b'\x01\0')
            bad('wrong-normal','map.wod',segments+6,b'\x12\x34')
            bad('wrong-origin','map.wod',segments+10,b'\x01\0')
            bad('leaf-list','map.wod',sectors+8,b'\0\0')
            bad('segment-gap','map.wod',leaves,b'\x03\0')
            bad('bbox-clips-sector','map.wod',nodes+12,b'\0\0')
            bad('zero-partition','map.wod',nodes+4,b'\0\0\0\0')
            bad('outside-start','scene.bin',40,struct.pack('<h',-1024))
            bad('reserved-start-field','scene.bin',46,b'\x01\0')
            bad('missing-texture','map.wod',sides+6,b'\xff\xff')
            bad('scripted-line','map.wod',lines+36,b'\x01\0')
            run([executables/'ssa_map_preview_check.exe',ROOT/'orig/SSA.gba',preview,'corridor',*bad_paths])
            source=corridor();source['thing'][0]['x']=384
            path=work/'raised.zip';compile_source(source,path)
            run([executables/'ssa_map_preview_check.exe',ROOT/'orig/SSA.gba',path,'raised'])
            path=build/'ssa-map-split-preview.zip';split=compile_source(split_layout(),path)
            assert struct.unpack_from('<H',split['map.wod'],14)[0]>5
            run([executables/'ssa_map_preview_check.exe',ROOT/'orig/SSA.gba',path,'split'])
            path=work/'triangle.zip';compile_source(polygons([[(0,0),(0,512),(512,0)]],start=(128,128)),path)
            run([executables/'ssa_map_preview_check.exe',ROOT/'orig/SSA.gba',path,'triangle'])
            for renderer in ('software','original'):
                snapshot=build/f'ssa-map-preview-{renderer}.bmp'
                args=[executables/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--map-preview',preview,'--smoke','--smoke-frames','1','--mute','--snapshot',snapshot]
                if renderer=='original': args.append('--original-renderer')
                run(args)
                evidence.setdefault('snapshots',{})[renderer]=str(snapshot.relative_to(ROOT))
            evidence.update(result='pass',targeted_invalid_packages=len(bad_paths),preview_sha256=hashlib.sha256(preview.read_bytes()).hexdigest())
    finally:
        (ROOT/'analysis/modding-map-preview-validation.json').write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__': main()
