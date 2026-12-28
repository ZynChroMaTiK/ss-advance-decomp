"""Private original prion execution, independent single-player scheduler and slot reuse."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text
SOURCES=('src/coop_motion.c','src/coop_weapons.c','src/coop_session.c','src/coop_internal.h',
         'src/weapon_runtime.c','include/ssa/weapon_runtime.h','include/ssa/coop_preview.h',
         'include/ssa/native_game.h','tests/test_coop_prion.c','tests/test_coop_selection.c',
         'scripts/test-coop-prion.py','src/coop_projectiles.c','src/coop_pickups.c','src/coop_cd.c','src/native_custom.inc','tests/test_projectile_runtime.py','tests/test_projectile_runtime.c','CMakeLists.txt','tests/test_coop_rockets.c','src/combat_runtime.c','include/ssa/combat_runtime.h','src/projectile_runtime.c','include/ssa/projectile_runtime.h','tests/test_coop_bomb.c','tests/test_native_arena.c','tests/test_special_weapons.c','src/projectile_extended.c','src/weapon_controller.c','src/actor_animation.c','src/enemy_navigation.c','src/enemy_hostile_internal.h','src/entity_runtime.c','src/coop_melee.c','src/enemy_contact_internal.h','src/enemy_control_runtime.c','src/enemy_cd_runtime.c','src/actor_animation_runtime.c','src/projectile_effect.c','tests/test_prion_targeting.c','tests/test_coop_hitscan.c','tests/test_coop_cannon.c')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-strike.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-prion-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for name,digest in report['source_sha256'].items():assert sha(ROOT/name)==digest,f'Stale prion source: {name}'
    for name,digest in report['executable_sha256'].items():assert sha(ROOT/name)==digest,f'Stale prion executable: {name}'
    legacy=ROOT/'analysis/native-projectile-runtime-validation.json';original=json.loads(legacy.read_text())
    for name,digest in original['source_sha256'].items():assert sha(ROOT/'src'/name)==digest,f'Stale projectile sanitizer source: {name}'
    report['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (legacy,ROOT/'analysis/coop-strike-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op prion, original projectile sanitizer and prior regression evidence')

def main():
    output=ROOT/'build/coop-prion';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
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
            package=output/f'prion-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_prion_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        counts=re.search(r'(\d+) observer/map cases, (\d+) single-player baseline steps, (\d+) shots, (\d+) guards, (\d+) conversions, (\d+) empty cases, (\d+) teammate contacts, (\d+) live retries, (\d+) cancellations, (\d+) repeated conversions, (\d+) melee cases, (\d+) cleanups, (\d+) full pools, (\d+) simultaneous cases, (\d+) cannon contacts',result.stdout)
        assert counts,result.stdout
        views,steps,shots,guards,conversions,empty,teammates,retries,cancels,repeats,melee,cleanups,full,simultaneous,contacts=map(int,counts.groups())
        assert (views,steps,conversions,empty)==(44,31680,88,22)
        assert (shots,guards,teammates,retries,cancels,repeats,melee,cleanups,full,simultaneous,contacts)==(176,308,44,3,6,3,3,3,3,3,3)
        legacy_checks={}
        for name in ('ssa_native_prion_targeting_check','ssa_native_special_weapons_check','ssa_native_arena_check'):
            checked=subprocess.run([str(native/(name+'.exe')),str(ROOT/'orig/SSA.gba')],cwd=work,capture_output=True,text=True,timeout=600)
            (output/(name+'.log')).write_text(checked.stdout+checked.stderr)
            assert checked.returncode==0,checked.stdout+checked.stderr
            legacy_checks[name]=checked.stdout.strip()
        assert json.loads(legacy_checks['ssa_native_special_weapons_check'])['result']=='pass'
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-22',status='entry17 partial: original prion execution;17/18 delivered',native=result.stdout.strip(),
            observer_map_cases=views,baseline_steps=steps,committed_shots=shots,atomic_guards=guards,conversions=conversions,empty_cases=empty,teammate_contacts=teammates,live_conversion_retries=retries,retry_cancellations=cancels,repeated_conversions=repeats,converted_melee_cases=melee,overlay_cleanups=cleanups,full_pool_cases=full,simultaneous_cases=simultaneous,cannon_prion_contacts=contacts,
            profiles=['BSP','convex','wide convex'],players=[2,4,16],weapon_ids=[7],renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,windows_original_regressions=legacy_checks,
            source_sha256={name:sha(ROOT/name) for name in SOURCES},
            executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe',native/'ssa_native_special_weapons_check.exe',native/'ssa_native_arena_check.exe',native/'ssa_native_prion_targeting_check.exe')},
            limitations='Private original Prion7/69 and E2 attachment for admitted CD/CE/D0/D5 only. Controlled actor/player positions, quiet presentation, independent full single-player scheduler from first enabled Prion intent. Separate actual shots test repeated conversion, health saturation and converted melee; direct player damage initiates overlay cleanup. Live-conversion retries use a private void hazard. Capacity parks genuine rockets and uses native release; conversion persists when E2 allocation cannot fit. Simultaneous players use radial sight lines. Other enemies/lifecycle/audio/network/launch remain; no uninterrupted playthrough or completion claim.')
        (ROOT/'analysis/coop-prion-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
