"""Private co-op original CE contact knockback and mixed CD lifecycle."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-knockback','coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-knockback':
            weapons=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale knockback source: {filename}'
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor'):
        path=ROOT/f'analysis/{name}-validation.json';assert json.loads(path.read_text())['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    path=ROOT/'analysis/native-combat-runtime-validation.json';legacy=json.loads(path.read_text())
    assert legacy['maps']==16 and legacy['assertions']>=26435
    for name,digest in legacy['source_sha256'].items():
        assert hashlib.sha256((ROOT/'src'/name).read_bytes()).hexdigest()==digest,f'Stale sanitizer source: {name}'
    evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('native-enemy-ranged','native-player-runtime','native-enemy-control-runtime'):
        path=ROOT/f'analysis/{name}-validation.json';legacy=json.loads(path.read_text())
        for filename,digest in legacy['source_sha256'].items():
            source=ROOT/filename if '/' in filename else ROOT/'src'/filename
            assert hashlib.sha256(source.read_bytes()).hexdigest()==digest,f'Stale {name} source: {filename}'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    weapons['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-knockback-validation.json').write_text(json.dumps(weapons,indent=2)+'\n')
    print('PASS current co-op CE knockback and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-knockback';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='team weapons Ω ') as tmp:
        work=Path(tmp)
        for players,kind in ((p,k) for k in (11,) for p in (2,4,16)):
            root=work/f'source{players}-{kind}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Original melee team traversal fixture',actors=[dict(type=kind,x=offset+1536,y=offset+512,delayTicks=120 if name=='second' else 0),dict(type=9 if name=='second' else 39,x=offset+2100 if name=='second' else offset+3500,y=offset+512)],loadout=dict(health=123,armor=40,weapons=[1,3],selected=3,ammo={'3':20}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}-{kind}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'knockback-{players}-{kind}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_knockback_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=300)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-09',status='entry17 partial: original CE contact knockback; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],maps_per_profile=2,
            observer_views=44,baseline_steps=48400,corpse_releases=44,fatal_retry_cases=3,spawn_clearance_cases=44,contact_target_cases=22,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_cd.c','src/coop_melee.c','src/coop_motion.c','src/coop_pickups.c','src/coop_internal.h',
                'src/native_custom.inc','include/ssa/coop_preview.h','src/enemy_ranged.c','src/enemy_control_runtime.c','include/ssa/enemy_control.h',
                'src/player_motion.c','src/player_runtime.c','include/ssa/player_motion.h','include/ssa/player_runtime.h',
                'tests/test_enemy_control_rom.py','tests/test_enemy_ranged_rom.py','tests/test_world_rom.py',
                'tests/test_actor_scene.c','tests/test_enemy_control_runtime.c','tests/test_enemy_control_runtime.py',
                'tests/test_coop_knockback.c','scripts/test-coop-knockback.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private original CD/CE/D0/D5 traversal only; no weapon firing or projectile simulation, other enemy controllers, conversion, team/self-damage rules, carry/progression, individual respawn, audio, networking or launch. Existing nearest living teammate projection; no new authored AI. Baselines reset target positions/impulses each tick, replenish health and use direct damage for pain/death. Separate controlled-waypoint contact fixtures check actual victim, next-phase impulse, peer priority and fatal/retry. No full playthrough claimed.')
        (ROOT/'analysis/coop-knockback-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources, original single-player CE baseline and matching backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
