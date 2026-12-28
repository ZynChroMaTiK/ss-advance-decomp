"""Private co-op explosion planning and independent campaign target evaluation."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-blasts':
            weapons=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale combat source: {filename}'
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor'):
        path=ROOT/f'analysis/{name}-validation.json';assert json.loads(path.read_text())['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    path=ROOT/'analysis/native-combat-runtime-validation.json';legacy=json.loads(path.read_text())
    assert legacy['maps']==16 and legacy['assertions']>=26435
    for name,digest in legacy['source_sha256'].items():
        assert hashlib.sha256((ROOT/'src'/name).read_bytes()).hexdigest()==digest,f'Stale sanitizer source: {name}'
    evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    weapons['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-blasts-validation.json').write_text(json.dumps(weapons,indent=2)+'\n')
    print('PASS current co-op blasts and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-blasts';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='team weapons Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Shared campaign blast fixture',actors=[dict(type=5,x=offset+1536,y=offset+512),dict(type=6,x=offset+2304,y=offset+512),dict(type=7,x=offset+2816,y=offset+512)],loadout=dict(health=123,armor=40,weapons=[1,3],selected=3,ammo={'3':20}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'blasts-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_blasts_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        counts=re.search(r'(\d+) observer/map views, (\d+) blast plans, (\d+) original single-target evaluations, (\d+) atomic rejection guards',r.stdout)
        assert counts,r.stdout
        views,plans,evaluations,guards=map(int,counts.groups())
        assert views==44 and plans>19184 and evaluations>298224
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: shared campaign blast planning; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],maps_per_profile=2,
            observer_views=views,blast_plans=plans,single_target_evaluations=evaluations,rejection_guards=guards,friendly_fire_policies=[False,True],boss_immunity_cases=88,pool_order_cases=44,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in ('src/combat_runtime.c','include/ssa/combat_runtime.h','tests/test_coop_blasts.c','scripts/test-coop-blasts.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private blast adapter only. Player-owned blasts retain original self-damage; teammate hits use the friendly-fire toggle. Both policies retain full read-only planning, including protected targets. Per-target co-op scaling deliberately prevents original running damage reduction from coupling different targets. No enemy or weapon dispatch, projectile delivery, death lifecycle, carry/progression, audio, network authority, launch UI or playable co-op. Synthetic registered projectile types verify attribution only.')
        (ROOT/'analysis/coop-blasts-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources, original single-target blast baseline and matching backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
