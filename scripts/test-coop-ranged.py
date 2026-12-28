"""Private original ranged execution, independent single-player scheduler and slot reuse."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text
SOURCES=('src/coop_motion.c','src/coop_weapons.c','src/coop_session.c','src/coop_internal.h',
         'src/weapon_runtime.c','include/ssa/weapon_runtime.h','include/ssa/coop_preview.h',
         'include/ssa/native_game.h','tests/test_coop_ranged.c','tests/test_coop_selection.c',
         'scripts/test-coop-ranged.py','src/coop_projectiles.c','src/coop_pickups.c','src/coop_cd.c','src/native_custom.inc','tests/test_projectile_runtime.py','tests/test_projectile_runtime.c','CMakeLists.txt','tests/test_coop_rockets.c','src/combat_runtime.c','include/ssa/combat_runtime.h','src/projectile_runtime.c','include/ssa/projectile_runtime.h','tests/test_coop_bomb.c','tests/test_native_arena.c','tests/test_special_weapons.c','src/projectile_extended.c','src/weapon_controller.c','src/actor_animation.c','src/enemy_navigation.c','src/enemy_hostile_internal.h','src/entity_runtime.c','src/coop_melee.c','src/enemy_ranged.c','src/enemy_control.c','src/projectile_controller.c','src/projectile_motion.c','src/enemy_contact_internal.h','src/enemy_control_runtime.c','src/enemy_cd_runtime.c','src/actor_animation_runtime.c','src/projectile_effect.c','tests/test_prion_targeting.c','tests/test_coop_hitscan.c','tests/test_coop_cannon.c')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-prion.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-ranged-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for name,digest in report['source_sha256'].items():assert sha(ROOT/name)==digest,f'Stale ranged source: {name}'
    for name,digest in report['executable_sha256'].items():assert sha(ROOT/name)==digest,f'Stale ranged executable: {name}'
    legacy=ROOT/'analysis/native-projectile-runtime-validation.json';original=json.loads(legacy.read_text())
    for name,digest in original['source_sha256'].items():assert sha(ROOT/'src'/name)==digest,f'Stale projectile sanitizer source: {name}'
    report['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (legacy,ROOT/'analysis/coop-prion-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op ranged, original projectile sanitizer and prior regression evidence')

def main():
    output=ROOT/'build/coop-ranged';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team firing ') as tmp:
        work=Path(tmp)
        for kind,players in ((kind,p) for kind in (8,5,13,10,12,16) for p in (2,4,16)):
            root=work/f'source{kind}-{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                actors=[dict(type=kind,x=offset+1536,y=offset+512)]
                if name=='second':actors.append(dict(type=7,x=offset+1600,y=offset+768))
                obj['gameplay']=dict(title='Original ranged co-op',actors=actors,loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{kind}-{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'ranged-{kind}-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_ranged_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        counts=re.search(r'(\d+) observer/map cases, (\d+) single-player steps, (\d+) shot observations, (\d+) damage ticks, (\d+) conversions, (\d+) corpse releases, (\d+) guards, (\d+) retired-source hits, (\d+) reused-source hits, (\d+) fatal retries, (\d+) cancellations, (\d+) full pools, (\d+) cannon contacts',result.stdout)
        assert counts,result.stdout
        views,steps,shots,hits,conversions,releases,guards,retired,reused,retries,cancels,full,contacts=map(int,counts.groups())
        assert (views,steps,conversions,releases)==(264,290400,132,264)
        assert hits>0 and shots>0 and guards==1848
        assert (retired,reused,retries,cancels,full,contacts)==(18,18,18,36,9,18)
        legacy_checks={}
        for name in ('ssa_native_prion_targeting_check','ssa_native_special_weapons_check','ssa_native_arena_check'):
            checked=subprocess.run([str(native/(name+'.exe')),str(ROOT/'orig/SSA.gba')],cwd=work,capture_output=True,text=True,timeout=600)
            (output/(name+'.log')).write_text(checked.stdout+checked.stderr)
            assert checked.returncode==0,checked.stdout+checked.stderr
            legacy_checks[name]=checked.stdout.strip()
        assert json.loads(legacy_checks['ssa_native_special_weapons_check'])['result']=='pass'
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-22',status='entry17 partial: original ranged execution;17/18 delivered',native=result.stdout.strip(),
            observer_map_cases=views,baseline_steps=steps,shot_observations=shots,damage_ticks=hits,conversions=conversions,corpse_releases=releases,atomic_guards=guards,retired_source_hits=retired,reused_source_hits=reused,fatal_retries=retries,retry_cancellations=cancels,full_pool_cases=full,cannon_contacts=contacts,
            profiles=['BSP','convex','wide convex'],players=[2,4,16],enemy_types=['CF','D1','D2','D3','D4','D6'],projectile_types=['66','67','6B'],renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,windows_original_regressions=legacy_checks,
            source_sha256={name:sha(ROOT/name) for name in SOURCES},
            executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe',native/'ssa_native_special_weapons_check.exe',native/'ssa_native_arena_check.exe',native/'ssa_native_prion_targeting_check.exe')},
            limitations='Private original non-boss ranged controllers with native66/67/6B attacks and original Prion conversion. Controlled actor/player positions, replenished target health, direct damage for pain/death, quiet presentation and independent full single-player scheduler. Lifetime fixtures park real enemy shots without extending timeout, then arrange contacts after shooter retirement/reuse. Capacity fixtures freeze enemies while filling the pool with real player rockets; mixed contacts position genuinely fired player cannon and enemy projectiles. Bosses, individual lifecycle, remaining audio/devices/network/launch remain; no uninterrupted playthrough or completion claim.')
        (ROOT/'analysis/coop-ranged-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
