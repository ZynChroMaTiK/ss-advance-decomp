"""Arena source/runtime discovery and independent native catalogue admission."""
from pathlib import Path
import hashlib,json,os,subprocess,sys,tempfile,time,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import arena_editor,mod_browser,prepared_cache,ssa_tool as tool,sprite_editor
from test_arena_items import item_fixture
from test_arena_discovery import records,path
from texture_fixtures import ROM

def main():
    output=ROOT/'build/arena-discovery';output.mkdir(exist_ok=True)
    if '--skip-unit' not in sys.argv:
        unit=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_discovery.py'],cwd=ROOT,capture_output=True,text=True,timeout=240)
        (ROOT/'build/arena-discovery-unit.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
    log=(ROOT/'build/arena-discovery-unit.log').read_text();assert 'Ran 8 tests' in log and '\nOK\n' in log
    with tempfile.TemporaryDirectory(dir=output,prefix='arena discovery Ω ') as tmp:
        work=Path(tmp);mods=work/'mods';mods.mkdir();source=work/'source';item_fixture(source)
        obj=tool.read_json(source/'definitions/map/first.map.json');obj['id']='arena:map/second';obj['gameplay']['title']='Second arena'
        m=tool.manifest(source);m['assets'][obj['id']]='definitions/map/second.map.json';tool.write_atomic(source/m['assets'][obj['id']],tool.dump(obj));tool.save_manifest(source,m)
        source_before=sprite_editor.source_files(source);gro=mods/'a-source.gro';tool.pack(source,gro)
        exported=output/'exported.ssamod';arena_editor.export(source,'arena:map/first',exported,tool,runtime=True)
        with zipfile.ZipFile(exported) as z:members={n:z.read(n) for n in z.namelist()}
        metadata=json.loads(members['mod.json']);metadata.update(id='packaged',title='Packaged arena');members['mod.json']=tool.dump(metadata);tool.write_zip(mods/'b-runtime.ssamod',members)
        metadata.update(id='invalid',title='Invalid arena');metadata['requiredCapabilities'].remove('arena-items-v1');members['mod.json']=tool.dump(metadata);tool.write_zip(mods/'c-invalid.ssamod',members)
        before={p.name:p.read_bytes() for p in mods.iterdir()};receipt=work/'catalogue.bin'
        data=mod_browser.discover(mods,ROM,work/'cache',lease_pid=os.getpid(),arenas=True);receipt.write_bytes(data)
        rows=records(data);assert len(rows)==4 and path(rows[0]).read_bytes()==exported.read_bytes()
        assert path(rows[0])!=path(rows[1]);assert path(rows[2])==mods/'b-runtime.ssamod'
        exe=ROOT/'build/native-windows/Release/ssa_arena_discovery_win32_check.exe';game=exe.with_name('ssa_native_game.exe')
        profile=work/'test-profile.dat';profile.write_bytes(b'preserve original profile')
        env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
        pinned=False
        with (output/'native.log').open('w',encoding='utf-8') as stream:
            p=subprocess.Popen([str(exe),str(ROM),str(mods),str(profile),str(receipt)],cwd=work,env=env,startupinfo=startup,stdout=stream,stderr=subprocess.STDOUT)
            try:
                deadline=time.monotonic()+150
                while p.poll() is None and time.monotonic()<deadline:
                    leases=list((work/'local').rglob(f'lease-{p.pid}.json'))
                    if len(leases)>=2:
                        token=prepared_cache.process_token(p.pid)
                        if token and all(tool.read_json(f)['birth']==token for f in leases):pinned=True
                    time.sleep(.05)
                code=p.wait(timeout=3)
            finally:
                if p.poll() is None:p.kill();p.wait()
        native=(output/'native.log').read_text(encoding='utf-8');assert code==0,native;assert pinned,'native PID/birth leases not observed'
        assert before=={p.name:p.read_bytes() for p in mods.iterdir()}
        assert source_before==sprite_editor.source_files(source)==sprite_editor.source_files(gro)
        assert profile.read_bytes()==b'preserve original profile' and not list(work.rglob('scores.dat')) and not list(work.rglob('multiplayer.dat'))
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (ROOT/'build/native-windows/Release/mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry16 partial: source/runtime arena discovery and native catalogue admission delivered',source_tests=8,
                    native=native.strip(),native_admitted_arenas=3,native_rejected_packages=1,malformed_receipts=5,changed_package_id_rejected=True,
                    source_package_matches_export=True,native_pid_birth_leases_observed=True,source_and_installed_fixture_files_preserved=True,
                    profile_sentinel_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,game)},
                    limitations='Catalogue admission only; multiplayer arena selection/launch controls still pending. Discovery treats arena-only sources separately from established campaign/replacement choices. Runtime .ssamod discovery is arena-only. No mixed consumers, co-op, live arena reload or showcase.')
        (ROOT/'analysis/arena-discovery-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(native.strip());print('PASS arena discovery, leases and exact source/export bytes')
if __name__=='__main__':main()
