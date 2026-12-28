"""Compile, admit, render and move through/against custom static sprite objects."""
import copy
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import map_compiler, map_source, runtime_mod
from sprite_fixtures import populate
from campaign_fixtures import campaign
from map_fixtures import corridor,text


def main():
    build=ROOT/'build';exe=build/'native-windows/Release';report={'result':'running','checks':[]}
    def run(args,cwd=ROOT):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=120)
        output=result.stdout+result.stderr
        report['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        if result.returncode:raise RuntimeError(output)
        print(output.strip())
    try:
        with tempfile.TemporaryDirectory(prefix='static-objects-',dir=build) as temporary:
            work=Path(temporary);root=work/'project';tool.init(root,'props');tool.new_map(root,'first')
            source,obj,sprite=populate(root,tool)
            decorative=build/'ssa-static-decorative.zip';solid=build/'ssa-static-solid.zip'
            tool.write_zip(decorative,map_compiler.compile_map(root,'props:map/first',tool))
            obj['collision']={'shape':'cylinder','radius':24,'height':64}
            tool.write_atomic(root/'definitions/object/prop.object.json',tool.dump(obj))
            entries=map_compiler.compile_map(root,'props:map/first',tool);tool.write_zip(solid,entries)
            at=len(entries['scene.bin'])-1024-16;bad=[]
            mutations=[('zero-count',at-4,b'\0\0'),('excess-count',at-4,b'\x11\0'),('truncated-second-object',at-4,b'\x02\0'),('count-reserved',at-2,b'\x01\0'),
                ('outside',at,struct.pack('<h',-100)),('start-overlap',at,struct.pack('<h',128)),
                ('boundary',at+2,struct.pack('<h',8)),('below-floor',at+4,struct.pack('<h',-1)),
                ('above-ceiling',at+4,struct.pack('<h',160)),('odd-width',at+6,struct.pack('<H',31)),
                ('huge-height',at+8,struct.pack('<H',65535)),('large-radius',at+10,struct.pack('<H',33)),
                ('large-cylinder-height',at+12,struct.pack('<H',257)),('radius-without-height',at+12,b'\0\0'),
                ('reserved',at+14,b'\x01\0'),('empty-image',at+16,bytes(1024))]
            for name,offset,value in mutations:
                e=dict(entries);data=bytearray(e['scene.bin']);data[offset:offset+len(value)]=value;e['scene.bin']=bytes(data)
                path=work/(name+'.zip');tool.write_zip(path,e);bad.append(path)
            for name,data in [('truncated',entries['scene.bin'][:-1]),('trailing',entries['scene.bin']+b'x'),
                              ('old-magic',b'SSAMAP01'+entries['scene.bin'][8:])]:
                e=dict(entries);e['scene.bin']=data;path=work/(name+'.zip');tool.write_zip(path,e);bad.append(path)
            run([exe/'ssa_static_objects_check.exe',ROOT/'orig/SSA.gba',solid,'solid',*bad])
            run([exe/'ssa_static_objects_check.exe',ROOT/'orig/SSA.gba',decorative,'decorative'])
            obj['collision']={'shape':'none'}
            tool.write_atomic(root/'definitions/object/prop.object.json',tool.dump(obj))
            many=copy.deepcopy(source)
            many['thing']+= [dict(source['thing'][1],user_ssa_id=f'prop{i}') for i in range(1,16)]
            tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(many)))
            many_path=work/'many.zip';tool.write_zip(many_path,map_compiler.compile_map(root,'props:map/first',tool))
            run([exe/'ssa_static_objects_check.exe',ROOT/'orig/SSA.gba',many_path,'many'])
            many['thing'].append(dict(source['thing'][1],user_ssa_id='excess'))
            tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(many)))
            try:map_compiler.compile_map(root,'props:map/first',tool)
            except ValueError:pass
            else:raise AssertionError('17 objects accepted')
            tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
            obj['collision']={'shape':'cylinder','radius':24,'height':64}
            tool.write_atomic(root/'definitions/object/prop.object.json',tool.dump(obj))
            # Native package checker also exercises checkpoint identity and walks
            # through a decorative object to the campaign exit.
            croot=work/'campaign';cid=campaign(croot);src,_,_=populate(croot,tool)
            src2=corridor();src2['sector'][2]['user_ssa_exit']='leave';src2['thing'].append(src['thing'][1])
            tool.write_atomic(croot/'maps/first.udmf',map_source.encode_source(text(src2)))
            package=build/'ssa-static-sprites.ssamod';runtime_mod.export(croot,package,tool,campaign_id=cid)
            with zipfile.ZipFile(package) as archive:outer={n:archive.read(n) for n in archive.namelist()}
            manifest=json.loads(outer['mod.json']);assert 'static-sprites-v1' in manifest['requiredCapabilities']
            repack=work/'repacked.ssamod';tool.write_zip(repack,dict(reversed(list(outer.items()))))
            release=work/'release.ssamod';changed=dict(outer);m=copy.deepcopy(manifest);m['release']='0.2.0';changed['mod.json']=tool.dump(m);tool.write_zip(release,changed)
            missing=work/'missing-cap.ssamod';m=copy.deepcopy(manifest);m['requiredCapabilities'].remove('static-sprites-v1');changed=dict(outer);changed['mod.json']=tool.dump(m);tool.write_zip(missing,changed)
            run([exe/'ssa_runtime_mod_check.exe',ROOT/'orig/SSA.gba',package,repack,release,missing])
            # Save source for the already available SLADE image/definition/map editors.
            tool.refresh_resources(root);tool.pack(root,build/'ssa-static-sprites.ssaproj')
            for renderer in ('software','original','vulkan'):
                snapshot=build/f'ssa-static-sprites-{renderer}.bmp'
                args=[exe/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--mod',package,'--smoke','--smoke-frames','2','--mute','--snapshot',snapshot]
                if renderer=='original':args.append('--original-renderer')
                if renderer=='vulkan':args.append('--vulkan')
                run(args,work)
                report.setdefault('snapshots',{})[renderer]=str(snapshot.relative_to(ROOT))
            report.update(result='pass',malformed_maps=len(bad),rom_sha256=hashlib.sha256((ROOT/'orig/SSA.gba').read_bytes()).hexdigest())
    finally:
        (ROOT/'analysis/modding-static-sprites-validation.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':main()
