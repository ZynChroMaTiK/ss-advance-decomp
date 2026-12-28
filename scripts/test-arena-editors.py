"""Arena-aware inspector transactions, real SLADE controls and native exports."""
from pathlib import Path
import hashlib,json,os,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source,sprite_editor
from test_arena_editors import fixture,operations,inspect,save
from test_actor_editor import fixture as actors
from test_atlas_editor import fixture as atlas
from map_fixtures import text

def arena_source(root):
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
    source=map_source.parse(map_source.read_source((root/obj['sourceMap']).read_bytes()))
    source['thing']=[t for t in source['thing'] if t['type']!=101]
    for t in source['thing']:
        if t['type']==1:t['type']=2
    source['thing'].append(dict(type=2,x=704,y=64,height=0,angle=90,user_ssa_id='arena_second'))
    blocks={k:source[k] for k in ('vertex','linedef','sidedef','sector','thing')}
    tool.write_atomic(root/obj['sourceMap'],map_source.encode_source(text(blocks)))
    return map_compiler.compile_arena(root,'props:map/first',tool)

def main():
    output=ROOT/'build/arena-editors';output.mkdir(exist_ok=True)
    if '--skip-unit' not in sys.argv:
        unit=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_editors.py'],cwd=ROOT,capture_output=True,text=True,timeout=180)
        (ROOT/'build/arena-editors-unit.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
    log=(ROOT/'build/arena-editors-unit.log').read_text();assert 'Ran 8 tests' in log and '\nOK\n' in log
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work=Path(tmp);exports=[];forms=[]
        composed=work/'composed';fixture(composed);archive=work/'composed.gro';tool.pack(composed,archive)
        baseline=map_compiler.compile_arena(composed,'arena:map/first',tool)
        for i,source in enumerate((composed,archive)):
            before=sprite_editor.source_files(source)
            for j,(module,path,change) in enumerate(operations()):
                state=inspect(module,source,path,work/f'model-{i}-{j}.zip');change(state);save(module,source,state,work/'request.bin')
            after=sprite_editor.source_files(source)
            assert before['maps/first.udmf']==after['maps/first.udmf'] and before['images/prop.png']==after['images/prop.png']
            folder=source
            if source.is_file():folder=work/'composed-restored';tool.unpack(source,folder)
            result=map_compiler.compile_arena(folder,'arena:map/first',tool)
            assert result['map.wod']==baseline['map.wod'] and result['starts.bin']==baseline['starts.bin'] and result['scene.bin']!=baseline['scene.bin']
            forms.append(result);path=output/f'composed-{i}.zip';tool.write_zip(path,result);exports.append(path)
        assert forms[0]==forms[1]
        # Existing real dialog routines operate on arena fixtures. Enemy definitions
        # remain unplaced drafts, never competitive enemy placements.
        actor=work/'actors';actors(actor);arena_source(actor);actor_gro=work/'actors.gro';tool.pack(actor,actor_gro)
        art=work/'atlas';atlas(art);arena_source(art);art_gro=work/'atlas.gro';tool.pack(art,art_gro)
        owned=work/'owned';atlas(owned);arena_source(owned)
        state=inspect(sprite_editor,owned,'definitions/object/prop.object.json',work/'owned-model.zip');save(sprite_editor,owned,state,work/'owned-state.bin')
        sources=[actor,actor_gro,art,art_gro,owned]
        before={str(s):sprite_editor.source_files(s) for s in sources}
        exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
        env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ACTOR_TEST_PROJECT=str(actor),SSA_ACTOR_TEST_ARCHIVE=str(actor_gro),
                 SSA_ATLAS_TEST_PROJECT=str(art),SSA_ATLAS_TEST_ARCHIVE=str(art_gro),SSA_ATLAS_TEST_OWNED=str(owned))
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
        for name in ('actor-editor-result.txt','atlas-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
        gui=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=360)
        messages={n:(results/n).read_text() if (results/n).exists() else 'MISSING' for n in ('actor-editor-result.txt','atlas-editor-result.txt','integration-result.txt')}
        (output/'slade.json').write_text(json.dumps(messages,indent=2)+'\n');assert gui.returncode==0 and all(v.startswith('PASS') for v in messages.values()),messages
        for i,source in enumerate(sources):
            after=sprite_editor.source_files(source);original=before[str(source)]
            assert after['maps/first.udmf']==original['maps/first.udmf'] and after['images/prop.png']==original['images/prop.png']
            allowed={'definitions/object/prop.object.json','definitions/enemy/guard.enemy.json','definitions/pickup/supply.pickup.json'} if i<2 else {'definitions/sprite/prop.sprite.json'}
            if source==owned:allowed.add('images/scenery/prop.png')
            assert {k for k in set(original)|set(after) if original.get(k)!=after.get(k)}<=allowed
            folder=source
            if source.is_file():folder=work/f'gui-restored-{i}';tool.unpack(source,folder)
            result=map_compiler.compile_arena(folder,'props:map/first',tool);path=output/f'slade-{i}.zip';tool.write_zip(path,result);exports.append(path)
        assert exports[2].read_bytes()==exports[3].read_bytes() and exports[4].read_bytes()==exports[5].read_bytes()
        native=ROOT/'build/native-windows/Release/ssa_arena_editors_check.exe'
        run=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),*map(str,exports)],capture_output=True,text=True,timeout=180)
        (output/'native.log').write_text(run.stdout+run.stderr);assert run.returncode==0,run.stdout+run.stderr
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (ROOT/'build/native-windows/Release/mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        report=dict(result='pass',date='2026-11-08',status='entry16 partial: arena-aware supported asset inspectors delivered',source_tests=8,
                    composed_inspector_edits=16,real_slade=messages,native=run.stdout.strip(),native_exports=len(exports),
                    source_geometry_and_original_art_preserved=True,folder_gro_exports_identical=True,backend_files=len(files),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,native)},
                    limitations='No new controls, gameplay or runtime formats. Real SLADE arena checks cover actor/atlas dialogs; all six inspector modules use their saved request protocols in the composed workflow. Arena settings, integrated Compile/Play, browser discovery and runtime package registration remain pending.')
        (ROOT/'analysis/arena-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(run.stdout.strip());print('PASS arena inspector workflow, transactions and packaged backends',flush=True)
if __name__=='__main__':main()
