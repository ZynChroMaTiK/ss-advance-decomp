"""Masked portal compilation, admission, three renderers and movement policies."""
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
import map_compiler,map_source,runtime_mod
from fence_fixtures import populate
from campaign_fixtures import campaign
from map_fixtures import text


def main():
    build=ROOT/'build';exe=build/'native-windows/Release';report={'result':'running','checks':[]}
    def run(args,cwd=ROOT):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=180)
        output=result.stdout+result.stderr;report['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        if result.returncode:raise RuntimeError(output)
        print(output.strip())
    try:
        with tempfile.TemporaryDirectory(prefix='masked-portals-',dir=build) as temporary:
            work=Path(temporary);root=work/'project';tool.init(root,'fences');tool.new_map(root,'first')
            src,_=populate(root,tool,True,True);solid=build/'ssa-fences-solid.zip';entries=map_compiler.compile_map(root,'fences:map/first',tool)
            tool.write_zip(solid,entries);tool.refresh_resources(root);tool.pack(root,build/'ssa-fences.ssaproj')
            bad=[];wod=entries['map.wod'];sides,lines=struct.unpack_from('<2I',wod,52)
            portal=next((i,l) for i,l in enumerate(src['linedef']) if l.get('twosided'));li,line=portal
            front=sides+12*line['sidefront'];back=sides+12*line['sideback']
            def mutate(name,entry,offset,value):
                e=dict(entries);data=bytearray(e[entry]);data[offset:offset+len(value)]=value;e[entry]=bytes(data)
                if entry=='map.wod':e['scene.bin']=e['scene.bin'][:8]+hashlib.sha256(e['map.wod']).digest()+e['scene.bin'][40:]
                path=work/(name+'.zip');tool.write_zip(path,e);bad.append(path)
            mutate('unpaired','map.wod',back+6,b'\xff\xff')
            mutate('vertical-offset','map.wod',front+2,b'\x01\0')
            mutate('opaque-reuse','map.wod',front+4,wod[front+6:front+8])
            mutate('unknown-flags','map.wod',lines+40*li+26,b'\x0d\0')
            mutate('unknown-scene-flags','scene.bin',50,b'\x02\0')
            mutate('missing-sprite-flag','scene.bin',50,b'\0\0')
            mutate('old-magic','scene.bin',0,b'SSAMAP02')
            mutate('trailing','scene.bin',len(entries['scene.bin']),b'x')
            run([exe/'ssa_masked_portals_check.exe',ROOT/'orig/SSA.gba',solid,'solid',*bad])
            for line in src['linedef']:
                if line.get('twosided'):line['blocking']=False
            tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(src)))
            try:map_compiler.compile_map(root,'fences:map/first',tool)
            except ValueError as error:assert 'passable screens' in str(error)
            else:raise AssertionError('passable screen accepted')
            croot=work/'campaign';cid=campaign(croot);src,_=populate(croot,tool,True,True)
            # Enter the exit through an open portal. The second portal remains fenced.
            src['sector'][1]['user_ssa_exit']='leave'
            first=next(line for line in src['linedef'] if line.get('twosided'))
            first['blocking']=False
            for side in (first['sidefront'],first['sideback']):src['sidedef'][side]['texturemiddle']='-'
            tool.write_atomic(croot/'maps/first.udmf',map_source.encode_source(text(src)))
            package=build/'ssa-fences.ssamod';runtime_mod.export(croot,package,tool,campaign_id=cid)
            with zipfile.ZipFile(package) as z:outer={n:z.read(n) for n in z.namelist()}
            manifest=json.loads(outer['mod.json']);assert 'masked-portals-v1' in manifest['requiredCapabilities']
            repack=work/'repacked.ssamod';tool.write_zip(repack,dict(reversed(list(outer.items()))))
            release=work/'release.ssamod';changed=dict(outer);m=copy.deepcopy(manifest);m['release']='0.2.0';changed['mod.json']=tool.dump(m);tool.write_zip(release,changed)
            invalid=[]
            for cap in ('masked-portals-v1','static-sprites-v1'):
                m=copy.deepcopy(manifest);m['requiredCapabilities'].remove(cap);changed=dict(outer);changed['mod.json']=tool.dump(m)
                path=work/(cap+'.ssamod');tool.write_zip(path,changed);invalid.append(path)
            run([exe/'ssa_runtime_mod_check.exe',ROOT/'orig/SSA.gba',package,repack,release,*invalid])
            for renderer,options in [('software',[]),('original',['--original-renderer']),('vulkan',['--vulkan'])]:
                snapshot=build/f'ssa-fences-{renderer}.bmp'
                run([exe/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--mod',package,'--smoke','--smoke-frames','2','--mute','--snapshot',snapshot,*options],work)
                report.setdefault('snapshots',{})[renderer]=str(snapshot.relative_to(ROOT))
            # Version 3 also works without an object extension/capability.
            src['thing']=[t for t in src['thing'] if t.get('type',1)==1]
            tool.write_atomic(croot/'maps/first.udmf',map_source.encode_source(text(src)))
            bare=work/'no-objects.ssamod';runtime_mod.export(croot,bare,tool,campaign_id=cid)
            with zipfile.ZipFile(bare) as z:caps=json.loads(z.read('mod.json'))['requiredCapabilities']
            assert 'masked-portals-v1' in caps and 'static-sprites-v1' not in caps
            run([exe/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--mod',bare,'--smoke','--smoke-frames','2','--mute','--original-renderer'],work)
            report.update(result='pass',malformed_maps=len(bad),rom_sha256=hashlib.sha256((ROOT/'orig/SSA.gba').read_bytes()).hexdigest())
    finally:(ROOT/'analysis/modding-masked-portals-validation.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':main()
