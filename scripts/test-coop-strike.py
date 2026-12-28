"""Private original strike execution, independent single-player scheduler and slot reuse."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text
SOURCES=('src/coop_motion.c','src/coop_weapons.c','src/coop_session.c','src/coop_internal.h',
         'src/weapon_runtime.c','include/ssa/weapon_runtime.h','include/ssa/coop_preview.h',
         'include/ssa/native_game.h','tests/test_coop_strike.c','tests/test_coop_selection.c',
         'scripts/test-coop-strike.py','src/coop_projectiles.c','src/coop_pickups.c','src/coop_cd.c','src/native_custom.inc','tests/test_projectile_runtime.py','tests/test_projectile_runtime.c','CMakeLists.txt','tests/test_coop_rockets.c','src/combat_runtime.c','include/ssa/combat_runtime.h','src/projectile_runtime.c','include/ssa/projectile_runtime.h','tests/test_coop_bomb.c','tests/test_native_arena.c','tests/test_special_weapons.c','src/projectile_extended.c','src/weapon_controller.c','src/actor_animation.c','src/enemy_navigation.c')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-bomb.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-strike-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for name,digest in report['source_sha256'].items():assert sha(ROOT/name)==digest,f'Stale strike source: {name}'
    for name,digest in report['executable_sha256'].items():assert sha(ROOT/name)==digest,f'Stale strike executable: {name}'
    legacy=ROOT/'analysis/native-projectile-runtime-validation.json';original=json.loads(legacy.read_text())
    for name,digest in original['source_sha256'].items():assert sha(ROOT/'src'/name)==digest,f'Stale projectile sanitizer source: {name}'
    report['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (legacy,ROOT/'analysis/coop-bomb-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op strike, original projectile sanitizer and prior regression evidence')

def main():
    output=ROOT/'build/coop-strike';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team firing ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Original co-op weapon firing',actors=[dict(type=48,x=offset+1536,y=offset+256)] if name=='first' else [dict(type=t,x=offset+1536+i*480,y=offset+640) for i,t in enumerate((7,11,6,9))],
                    loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'strike-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_strike_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        counts=re.search(r'(\d+) observer/map cases, (\d+) single-player baseline steps, (\d+) shots, (\d+) guards, (\d+) falling steps, (\d+) landings, (\d+) empty cases, (\d+) teammate cases, (\d+) fatal retries, (\d+) simultaneous casts, (\d+) full pools, (\d+) live-effect retries, (\d+) cancellations',result.stdout)
        assert counts,result.stdout
        views,steps,shots,guards,falls,landings,empty,teams,retries,simultaneous,full,live_retries,cancels=map(int,counts.groups())
        assert (views,steps,empty,teams,retries)==(44,31680,22,44,22)
        assert (simultaneous,full,live_retries,cancels)==(3,3,3,6)
        assert (shots,guards,falls,landings)==(88,198,792,88)
        legacy_checks={}
        for name in ('ssa_native_special_weapons_check','ssa_native_arena_check'):
            checked=subprocess.run([str(native/(name+'.exe')),str(ROOT/'orig/SSA.gba')],cwd=work,capture_output=True,text=True,timeout=600)
            (output/(name+'.log')).write_text(checked.stdout+checked.stderr)
            assert checked.returncode==0,checked.stdout+checked.stderr
            legacy_checks[name]=checked.stdout.strip()
        assert json.loads(legacy_checks['ssa_native_special_weapons_check'])['result']=='pass'
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: original strike execution;17/18 delivered',native=result.stdout.strip(),
            observer_map_cases=views,baseline_steps=steps,committed_shots=shots,atomic_guards=guards,falling_steps=falls,landings=landings,empty_cases=empty,teammate_cases=teams,fatal_retries=retries,simultaneous_cases=simultaneous,full_pool_cases=full,live_effect_retries=live_retries,retry_cancellations=cancels,
            profiles=['BSP','convex','wide convex'],players=[2,4,16],weapon_ids=[9],renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,windows_original_regressions=legacy_checks,
            source_sha256={name:sha(ROOT/name) for name in SOURCES},
            executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe',native/'ssa_native_special_weapons_check.exe',native/'ssa_native_arena_check.exe')},
            limitations='Private original weapon9/typeE3 with unchanged falling controller and no player hit/kill credit. Separate private caster provenance applies Friendly fire and self-damage. Controlled authored target positions in independent full single-player scheduler; quiet sound/particles/flash. Actual effect impacts cause22 policy fatalities;3 separate void hazards retain live effects for6 retry cancellation checks. Simultaneous casts use clear radial sight lines. Capacity fixtures park genuine rockets, raise private enemy health to30000, use god mode and explicitly release one native slot. Player/target positioning is controlled. Prion7 is validated by its separate gate; remaining original enemies/lifecycle/audio/network/launch remain; no uninterrupted playthrough or completion claim.')
        (ROOT/'analysis/coop-strike-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
