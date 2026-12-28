"""Runtime arena packages: independent admission, identity and actual UDP play."""
from pathlib import Path
import copy,hashlib,io,json,os,socket,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import arena_editor,map_compiler,map_source,runtime_mod,ssa_tool as tool,sprite_editor
from test_arena_items import item_fixture
from test_arena_preview import fixture
from map_fixtures import text

def slade_evidence():
    output=ROOT/'build/arena-package';exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
    settings=json.loads((ROOT/'analysis/arena-settings-validation.json').read_text());assert settings['result']=='pass'
    for name,value in settings['executable_sha256'].items():assert hashlib.sha256((ROOT/name).read_bytes()).hexdigest()==value
    packages=[]
    for i in range(2):
        path=output/f'slade-{i}.ssamod';path.write_bytes((results/f'arena-package-{i}.ssamod').read_bytes());packages.append(path)
        with zipfile.ZipFile(path) as z:members={n:z.read(n) for n in z.namelist()}
        with zipfile.ZipFile(results/f'arena-compiled-{i}.zip') as z:preview={n:z.read(n) for n in z.namelist()}
        assert {k[8:]:v for k,v in members.items() if k.startswith('content/')}==preview
        m=json.loads(members['mod.json']);assert m['kind']=='arena' and m['version']==2
        assert m['payloadSha256']==runtime_mod.content_digest({k:v for k,v in members.items() if k.startswith('content/')})
    assert packages[0].read_bytes()==packages[1].read_bytes()
    m['release']='99.0.0';members['mod.json']=tool.dump(m);changed=output/'slade-release.ssamod';tool.write_zip(changed,members)
    native=ROOT/'build/native-windows/Release/ssa_arena_package_check.exe'
    r=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),*map(str,packages),str(changed),str(output/'geometry.ssamod')],cwd=output,capture_output=True,text=True,timeout=90)
    (output/'slade-admission.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    path=ROOT/'analysis/arena-package-validation.json';report=json.loads(path.read_text());report['slade_runtime_exports']=2
    report['slade_native_admission']=r.stdout.strip();report['slade_workflow_evidence']='analysis/arena-settings-validation.json'
    report['executable_sha256'][str(exe.relative_to(ROOT))]=hashlib.sha256(exe.read_bytes()).hexdigest();path.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS real SLADE folder/GRO runtime exports, exact preview payloads and native admission')

def main():
    output=ROOT/'build/arena-package';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';rom=ROOT/'orig/SSA.gba'
    if '--skip-unit' not in sys.argv:
        r=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_package.py'],cwd=ROOT,capture_output=True,text=True,timeout=180)
        (ROOT/'build/arena-package-unit.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    log=(ROOT/'build/arena-package-unit.log').read_text();assert 'Ran 6 tests' in log and '\nOK\n' in log
    with tempfile.TemporaryDirectory(dir=output,prefix='runtime arena ') as tmp:
        work=Path(tmp);source=work/'source';item_fixture(source);gro=work/'source.gro';tool.pack(source,gro);before=sprite_editor.source_files(source)
        package=output/'arena.ssamod';arena_editor.export(source,'arena:map/first',package,tool,runtime=True)
        gro_export=work/'gro.ssamod';arena_editor.export(gro,'arena:map/first',gro_export,tool,runtime=True);assert package.read_bytes()==gro_export.read_bytes()
        with zipfile.ZipFile(package) as z:members={n:z.read(n) for n in z.namelist()}
        # Metadata and ordering may differ; logical content/manifest must still agree.
        repacked=output/'repacked.ssamod'
        with zipfile.ZipFile(repacked,'w') as z:
            for name,data in reversed(list(members.items())):
                info=zipfile.ZipInfo(name,(2020,2,3,4,5,6));info.create_system=3;info.external_attr=0o100644<<16;z.writestr(info,data)
        release=copy.deepcopy(members);meta=json.loads(release['mod.json']);meta['release']='2.0.0';release['mod.json']=tool.dump(meta)
        changed=output/'changed-release.ssamod';tool.write_zip(changed,release)
        geometry=work/'geometry';blocks=fixture(geometry);geometry_pack=output/'geometry.ssamod';arena_editor.export(geometry,'arena:map/first',geometry_pack,tool,runtime=True)
        blocks['thing']=[t for t in blocks['thing'] if t['type']!=2 or t['user_ssa_id']=='start0'];tool.write_atomic(geometry/'maps/first.udmf',map_source.encode_source(text(blocks)))
        one=output/'single.zip';tool.write_zip(one,map_compiler.compile_arena(geometry,'arena:map/first',tool))
        onepack=output/'single.ssamod';arena_editor.export(geometry,'arena:map/first',onepack,tool,runtime=True)
        bad=[]
        def malformed(name,change,rebind=False):
            data=copy.deepcopy(members);m=json.loads(data['mod.json']);change(data,m)
            if rebind:m['payloadSha256']=runtime_mod.content_digest({k:v for k,v in data.items() if k!='mod.json'})
            data['mod.json']=tool.dump(m);path=output/f'bad-{name}.ssamod';tool.write_zip(path,data);bad.append(path)
        malformed('missing-items',lambda d,m:m['requiredCapabilities'].remove('arena-items-v1'))
        malformed('unknown-capability',lambda d,m:m['requiredCapabilities'].append('custom-ai-v1'))
        malformed('extra-campaign-capability',lambda d,m:m['requiredCapabilities'].append('linear-campaign-v1'))
        malformed('wrong-kind',lambda d,m:m.update(kind='campaign'))
        malformed('legacy-version',lambda d,m:m.update(version=1))
        malformed('wrong-rom',lambda d,m:m.update(baseRomSha256='0'*64))
        malformed('wrong-payload',lambda d,m:m.update(payloadSha256='0'*64))
        malformed('extra-member',lambda d,m:d.update({'content/unknown.bin':b'unknown'}),True)
        malformed('missing-scene',lambda d,m:d.pop('content/scene.bin'),True)
        malformed('bad-starts',lambda d,m:d.update({'content/starts.bin':b'BADSTART'+d['content/starts.bin'][8:]}),True)
        malformed('wall-start',lambda d,m:d.update({'content/starts.bin':d['content/starts.bin'][:16]+struct.pack('<h',0)+d['content/starts.bin'][18:]}),True)
        malformed('schedule',lambda d,m:d.update({'content/starts.bin':d['content/starts.bin'][:14]+struct.pack('<H',99)+d['content/starts.bin'][16:]}),True)
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
        env=dict(os.environ,SSA_PYTHON=sys.executable)
        def run(exe,args,name,timeout=180):
            r=subprocess.run([str(native/exe),*map(str,args)],cwd=work,env=env,startupinfo=startup,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=timeout)
            (output/f'{name}.log').write_text(r.stdout+r.stderr,encoding='utf-8');assert r.returncode==0,r.stdout+r.stderr;return r.stdout.strip()
        admission=run('ssa_arena_package_check.exe',[rom,package,repacked,changed,geometry_pack,*bad],'admission')
        menus=run('ssa_custom_arena_win32_check.exe',[rom,package,repacked,one,'--package'],'menus')
        sessions=[]
        def peers(name,paths,matching=True,preview=False):
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            processes=[];streams=[]
            try:
                for peer,path in enumerate(paths):
                    renderer=['--original-renderer'] if peer%3==0 else ['--vulkan'] if peer%3==1 else []
                    args=[str(native/'ssa_native_game.exe'),str(rom),*(['--host',str(len(paths))] if not peer else ['--join','127.0.0.1']),
                          '--arena-preview' if preview and peer else '--arena-mod',str(path),'--port',str(port),'--net-frames','360','--mute','--resolution','320x240',*renderer]
                    stream=(output/f'{name}-{peer}.log').open('w',encoding='utf-8');streams.append(stream)
                    processes.append(subprocess.Popen(args,cwd=work,env=env,startupinfo=startup,stdout=stream,stderr=subprocess.STDOUT))
                codes=[p.wait(timeout=75) for p in processes]
            finally:
                for p in processes:
                    if p.poll() is None:p.kill();p.wait()
                for stream in streams:stream.close()
            logs=[(output/f'{name}-{i}.log').read_text(encoding='utf-8',errors='replace') for i in range(len(paths))]
            assert (codes==[0]*len(paths) and all('360 synchronized simulation ticks' in x for x in logs)) if matching else (all(c!=0 for c in codes) and all('mod mismatch' in x for x in logs)),(codes,logs)
            sessions.append(dict(name=name,players=len(paths),matching=matching,exit_codes=codes));print(name,codes,flush=True)
        peers('two-peers',[package,repacked]);peers('four-peers',[package,repacked,package,repacked])
        peers('release-mismatch',[package,changed],False)
        preview=output/'preview.zip';tool.write_zip(preview,map_compiler.compile_arena(source,'arena:map/first',tool))
        peers('preview-mismatch',[package,preview],False,True)
        rejects=[]
        for name,args in [('singleplayer',['--mod',package]),('original-level',['--host','1','--arena-mod',package,'--level','0']),
                          ('original-arena',['--host','1','--arena-mod',package,'--arena','1']),('browser',['--host','1','--arena-mod',package,'--mods-dir',work]),
                          ('capacity',['--host','2','--arena-mod',onepack]),('bad-package',['--host','1','--arena-mod',bad[-1]])]:
            r=subprocess.run([str(native/'ssa_native_game.exe'),str(rom),*map(str,args),'--mute'],cwd=work,env=env,startupinfo=startup,capture_output=True,text=True,timeout=45)
            (output/f'reject-{name}.log').write_text(r.stdout+r.stderr);assert r.returncode!=0 and 'synchronized simulation ticks' not in r.stderr;rejects.append(name)
        assert before==sprite_editor.source_files(source)==sprite_editor.source_files(gro)
        assert not list(work.rglob('save.dat*')) and not list(work.rglob('scores.dat'))
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        report=dict(result='pass',date='2026-11-08',status='entry16 partial: single-arena runtime packages and explicit Host/Join delivered',source_tests=6,
                    admission=admission,malformed_packages=len(bad),menus=menus,sessions=sessions,frontend_rejections=rejects,
                    folder_gro_exports_identical=True,source_preserved=True,no_saves=True,backend_files=len(files),backend_distributions_identical=True,
                    executable_sha256={str((native/n).relative_to(ROOT)):hashlib.sha256((native/n).read_bytes()).hexdigest() for n in ('ssa_native_game.exe','ssa_arena_package_check.exe','ssa_custom_arena_win32_check.exe')},
                    limitations='Single selected arena per flat v2 package; no linked or original replacement banks, arena live reload, browser discovery, co-op or showcase. Package identity includes manifest/release; raw previews require other raw-preview peers.')
        (ROOT/'analysis/arena-package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(admission);print(menus)
if __name__=='__main__':
    if '--slade-evidence' in sys.argv:slade_evidence()
    else:main()
