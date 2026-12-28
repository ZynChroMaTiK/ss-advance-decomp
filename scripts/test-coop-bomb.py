"""Private original bomb execution, independent single-player scheduler and sector/control policy."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text
SOURCES=('src/coop_motion.c','src/coop_weapons.c','src/coop_session.c','src/coop_internal.h',
         'src/weapon_runtime.c','include/ssa/weapon_runtime.h','include/ssa/coop_preview.h',
         'include/ssa/native_game.h','tests/test_coop_bomb.c','tests/test_coop_selection.c',
         'scripts/test-coop-bomb.py','src/coop_projectiles.c','src/coop_pickups.c','src/coop_cd.c','src/native_custom.inc','tests/test_projectile_runtime.py','tests/test_projectile_runtime.c','CMakeLists.txt','tests/test_coop_rockets.c','src/combat_runtime.c','include/ssa/combat_runtime.h','tests/test_coop_cannon.c')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-cannon.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-bomb-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for name,digest in report['source_sha256'].items():assert sha(ROOT/name)==digest,f'Stale bomb source: {name}'
    for name,digest in report['executable_sha256'].items():assert sha(ROOT/name)==digest,f'Stale bomb executable: {name}'
    legacy=ROOT/'analysis/native-projectile-runtime-validation.json';original=json.loads(legacy.read_text())
    for name,digest in original['source_sha256'].items():assert sha(ROOT/'src'/name)==digest,f'Stale projectile sanitizer source: {name}'
    report['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (legacy,ROOT/'analysis/coop-cannon-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op bomb, original projectile sanitizer and prior regression evidence')

def main():
    output=ROOT/'build/coop-bomb';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team firing ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Original co-op weapon firing',actors=[dict(type=48,x=offset+1536,y=offset+256)] if name=='first' else [dict(type=7,x=offset+1536,y=offset+640),dict(type=7,x=offset+3584,y=offset+640),dict(type=7,x=offset+2560,y=offset+640,afterKills=2,delayTicks=5),dict(type=7,x=offset+3800,y=offset+640,afterKills=64)],
                    loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'bomb-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_bomb_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        counts=re.search(r'(\d+) observer/map cases, (\d+) single-player baseline steps, (\d+) shots, (\d+) guards, (\d+) simultaneous team cases, (\d+) sector/control cases, (\d+) hazard retries, (\d+) cancellations',result.stdout)
        assert counts,result.stdout
        views,steps,shots,guards,teams,controls,retries,cancels=map(int,counts.groups())
        assert (views,steps,shots,teams)==(44,31680,132,88) and guards>=264
        assert (controls,retries,cancels)==(3,3,6)
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: original bomb execution;17/18 delivered',native=result.stdout.strip(),
            observer_map_cases=views,baseline_steps=steps,committed_shots=shots,atomic_guards=guards,simultaneous_team_cases=teams,sector_control_cases=controls,hazard_retries=retries,retry_cancellations=cancels,
            profiles=['BSP','convex','wide convex'],players=[2,4,16],weapon_ids=[8],renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:sha(ROOT/name) for name in SOURCES},
            executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private original weapon8, enemy-only zero-radius sector-reject blast; no invented player damage or projectile. Controlled enemy positions and quiet presentation in independent single-player scheduler. Actual firing, cooldown, depletion/fallback, delayed kill-count waves, pause/atomic rejection, all-player simultaneous bombs with Friendly fire off/on. Private reject-table fixture tests excluded sector then restored visibility; disabled input, switching, cooldown pause and explicit retry after separate void-floor hazard (not bomb damage). Other weapon milestones are validated separately; other original controllers, individual lifecycle, remaining audio/devices/network/launch remain; no playthrough or completion claim.')
        (ROOT/'analysis/coop-bomb-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()

