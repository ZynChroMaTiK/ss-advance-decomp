"""Arena settings controls, saved-folder/GRO compile and native source play."""
from pathlib import Path
import hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,sprite_editor
from test_arena_items import item_fixture

def main():
    output=ROOT/'build/arena-settings';output.mkdir(exist_ok=True)
    if '--skip-unit' not in sys.argv:
        unit=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_settings.py'],cwd=ROOT,capture_output=True,text=True,timeout=240)
        (ROOT/'build/arena-settings-unit.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
    log=(ROOT/'build/arena-settings-unit.log').read_text();assert 'Ran 9 tests' in log and '\nOK\n' in log
    with tempfile.TemporaryDirectory(dir=output,prefix='arena settings ') as tmp:
        work=Path(tmp);source=work/'source';item_fixture(source);archive=work/'source.gro';tool.pack(source,archive)
        sources=[source,archive];before={str(p):sprite_editor.source_files(p) for p in sources}
        exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';game=ROOT/'build/native-windows/Release/ssa_native_game.exe';rom=ROOT/'orig/SSA.gba'
        results=exe.parent/'ssa-selftest'
        env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ARENA_TEST_PROJECT=str(source),SSA_ARENA_TEST_ARCHIVE=str(archive),
                 SSA_ARENA_TEST_GAME=str(game),SSA_ARENA_TEST_ROM=str(rom),SSA_ARENA_TEST_CACHE=str(work/'cache'))
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
        names=('arena-editor-result.txt','integration-result.txt')
        for name in names:(results/name).unlink(missing_ok=True)
        gui=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=300)
        messages={n:(results/n).read_text() if (results/n).exists() else 'MISSING' for n in names}
        (output/'slade.json').write_text(json.dumps(messages,indent=2)+'\n');assert gui.returncode==0 and all(v.startswith('PASS') for v in messages.values()),messages
        exports=[];plays=[]
        for i,source in enumerate(sources):
            after=sprite_editor.source_files(source);original=before[str(source)]
            assert {k for k in set(original)|set(after) if original.get(k)!=after.get(k)}=={'definitions/map/first.map.json'}
            obj=json.loads(after['definitions/map/first.map.json']);assert obj['gameplay']==dict(title='Arena original items',arenaRespawn=13)
            path=output/f'compiled-{i}.zip';path.write_bytes((results/f'arena-compiled-{i}.zip').read_bytes());exports.append(path)
            play=(results/f'arena-play-{i+1}.log').read_text();(output/f'play-{i}.log').write_text(play)
            assert 'Arena playtest finished.' in play and '360 synchronized simulation ticks' in play,play
            plays.append(play)
        assert exports[0].read_bytes()==exports[1].read_bytes()
        assert not list(work.rglob('*.sav'))
        native=ROOT/'build/native-windows/Release/ssa_arena_editors_check.exe'
        run=subprocess.run([str(native),str(rom),*map(str,exports)],capture_output=True,text=True,timeout=120)
        (output/'native.log').write_text(run.stdout+run.stderr);assert run.returncode==0,run.stdout+run.stderr
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (ROOT/'build/native-windows/Release/mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        report=dict(result='pass',date='2026-11-08',status='entry16 partial: arena settings, compile and solo play actions delivered',source_tests=9,
                    real_slade=messages,native=run.stdout.strip(),native_exports=len(exports),native_source_playtests=2,playtest_ticks=360,
                    only_selected_map_definition_changed=True,folder_gro_exports_identical=True,no_saves=True,
                    backend_files=len(files),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,game,native)},
                    limitations='Original schedules only; no arena reload, new gameplay or runtime format. Play Arena is a solo test session and holds editing until game exit. Browser discovery, runtime arena packages and co-op remain pending.')
        (ROOT/'analysis/arena-settings-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(run.stdout.strip());print('PASS arena settings, compile, native source play and packaged backends',flush=True)
if __name__=='__main__':main()
