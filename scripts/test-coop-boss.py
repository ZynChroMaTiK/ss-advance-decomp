"""Bounded original boss phases, complete controllers and fresh-entry retry."""
from pathlib import Path
import hashlib,json,os,re,runpy,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-boss-projectiles.py'))
from test_boss_phases import fixture
import ssa_tool as tool,coop_compiler,map_compiler,sprite_editor
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('tests/test_coop_boss.c','scripts/test-coop-boss.py','src/native_game.c','src/map_preview_gameplay.inc','include/ssa/custom_level.h','include/ssa/enemy_control_runtime.h','editors/slade-ssa/backend/gameplay_compiler.py','editors/slade-ssa/backend/encounter_editor.py','editors/slade-ssa/schemas/map.schema.json','editors/slade-ssa/tests/test_boss_phases.py','editors/slade-ssa/overlay/src/MainEditor/SSA/SSAEncounterEditor.inc')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def editor_check(work):
    folder=work/'editor';fixture(folder);packed=work/'editor.gro';tool.pack(folder,packed);before=sprite_editor.source_files(folder)
    exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
    env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ENCOUNTER_TEST_PROJECT=str(folder),SSA_ENCOUNTER_TEST_ARCHIVE=str(packed))
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    for name in ('encounter-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
    result=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
    assert result.returncode==0,result.returncode
    for name in ('encounter-editor-result.txt','integration-result.txt'):assert (results/name).read_text().startswith('PASS')
    for source in (folder,packed):
        if source.is_file():stage=work/'editor-restored';tool.unpack(source,stage)
        else:stage=source
        after=sprite_editor.source_files(stage);path='definitions/map/first.map.json'
        assert set(before)==set(after) and {n for n in before if before[n]!=after[n]}=={path}
        old=tool.parse_json(before[path].decode());new=tool.read_json(stage/path);old['gameplay']['bossPhases']=['wave1','wave0'];assert old==new
        scene=map_compiler.compile_map(stage,'campaign:map/first',tool,campaign=True)['scene.bin'];at=scene.index(b'SSABOSS1')
        assert struct.unpack_from('<HHQQ',scene,at+8)==(1,0,4,2)
    return 'PASS real boss group controls, invalid/missing/duplicate groups, swapped phases, folder/GRO save/reopen, stale rejection and compiled masks'
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-boss-projectiles.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-boss-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for key in ('source_sha256','executable_sha256'):
        for name,digest in report[key].items():assert sha(ROOT/name)==digest,f'Stale boss evidence: {name}'
    report['regression_evidence_sha256']={'analysis/coop-boss-projectiles-validation.json':sha(ROOT/'analysis/coop-boss-projectiles-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current bounded boss phases and prior regression evidence')
def main():
    output=ROOT/'build/coop-boss';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[];malformed=[]
    with tempfile.TemporaryDirectory(prefix='SSA bounded boss ') as tmp:
        work=Path(tmp)
        for kind,players in ((kind,p) for kind in (15,14) for p in (2,4,16)):
            root=work/f'source{kind}-{players}';plan=fixture(root,players,players!=2,20000 if players==16 else 0,kind)
            before=sprite_editor.source_files(root);plan_file=work/'plan.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'boss-{kind}-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
            if not malformed:
                entries=map_compiler.compile_map(root,'campaign:map/first',tool,campaign=True);scene=entries['scene.bin'];at=scene.index(b'SSABOSS1')
                for label,values in (('reserved',(1,1,2,4)),('zero-boss',(0,0,2,4)),('far-boss',(65,0,2,4)),('wrong-boss',(2,0,2,4)),('empty',(1,0,0,4)),('overlap',(1,0,2,2)),('far-member',(1,0,8,4)),('boss-member',(1,0,1,4))):
                    bad=dict(entries);bad['scene.bin']=scene[:at+8]+struct.pack('<HHQQ',*values)+scene[at+28:]
                    path=output/f'invalid-{label}.zip';tool.write_zip(path,bad);malformed.append(path)
                for label,data in (('magic',scene[:at]+b'BADBOSS1'+scene[at+8:]),('short',scene[:at+27])):
                    bad=dict(entries);bad['scene.bin']=data;path=output/f'invalid-{label}.zip';tool.write_zip(path,bad);malformed.append(path)
        exe=native/'ssa_coop_boss_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages+malformed)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        match=re.search(r'(\d+) observer cases, (\d+) single-player steps, (\d+) summons, (\d+) boss releases, (\d+) guards, (\d+) retries, (\d+) cancellations, (\d+) malformed maps, (\d+) phase waits, (\d+) advances',result.stdout);assert match,result.stdout
        views,steps,summons,releases,guards,retries,cancels,bad,waits,advances=map(int,match.groups())
        assert (views,steps,releases,guards,retries,cancels,bad,waits,advances)==(44,237600,44,528,6,24,10,6,6) and summons>=132
        editor=editor_check(work)
        unit=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_boss_phases.py'],cwd=ROOT,capture_output=True,text=True,timeout=180)
        (output/'authoring.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-22',status='entry17 partial: bounded original bosses;17/18 delivered',native=result.stdout.strip(),observer_cases=views,baseline_steps=steps,summons=summons,boss_releases=releases,guards=guards,retries=retries,cancellations=cancels,malformed_maps=bad,phase_waits=waits,advances=advances,editor=editor,authoring_tests=unit.stderr.strip(),backend_files=len(backends),backend_distributions_identical=True,
            source_preserved=True,players=[2,4,16],profiles=['BSP','convex','wide convex'],renderers=['Original','Software','Vulkan'],
            source_sha256={name:sha(ROOT/name) for name in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe',ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe')},
            limitations='Controlled stationary targets, replenished health and direct credited damage for wave and boss deaths. Independent full single-player scheduler comparison; no uninterrupted playthrough. Groups are one-shot, retaining authored conditions and original spawn clearance. Individual lifecycle, remaining audio/devices/network/launch remain.')
        (ROOT/'analysis/coop-boss-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
