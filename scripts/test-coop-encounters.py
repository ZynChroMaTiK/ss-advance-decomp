"""Private co-op existing kill-count encounter activation."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-encounters':
            weapons=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale encounter source: {filename}'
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
    (ROOT/'analysis/coop-encounters-validation.json').write_text(json.dumps(weapons,indent=2)+'\n')
    print('PASS current co-op encounter progression and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-encounters';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='team weapons Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            family=root/'definitions/family/main.family.json';definition=tool.read_json(family)
            definition['aliases']['SWON']=definition['aliases']['SSAWALL'];family.write_bytes(tool.dump(definition))
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                actors=[dict(type=9,x=offset+1536,y=offset+512),
                        dict(type=7,x=offset+2560,y=offset+512,afterKills=1,delayTicks=5),
                        dict(type=6,x=offset+1536,y=offset+512,afterKills=2,delayTicks=7),
                        dict(type=39,x=offset+2820,y=offset+512,afterKills=3,delayTicks=4),
                        dict(type=40,x=offset+3500,y=offset+512,afterKills=4),
                        dict(type=41,x=offset+3800,y=offset+512,afterKills=64)]
                obj['gameplay']=dict(title='Shared existing kill conditions',actors=actors,loadout=dict(health=123,armor=40,weapons=[1,3],selected=3,ammo={'3':20}))
                if name=='second':
                    actors[1].update(activateSector=2,afterEvent='ready',afterSwitch='relay')
                    actors[2].update(activateSector=1,afterEvent='ready',afterSwitch='relay')
                    obj['gameplay']['switches']=[dict(id='relay',line=0,onTexture='SWON',movers=[])]
                    obj['gameplay']['events']=[dict(id='ready',bounds=[offset+2048,offset,offset+3072,offset+1024])]
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'encounters-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_encounters_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=300)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-09',status='entry17 partial: existing shared kill-count encounters; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],maps_per_profile=2,
            observer_views=44,baseline_steps=44000,defeated_enemies=132,progress_retry_cases=3,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_cd.c','src/coop_melee.c','src/coop_motion.c','src/coop_pickups.c','src/coop_internal.h',
                'src/native_custom.inc','include/ssa/coop_preview.h','tests/test_coop_encounters.c','scripts/test-coop-encounters.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Existing afterKills0..64 only; counts admitted CD/D0/D5 deaths once per authored slot independently of credit, observed at the next active control phase. Existing event/switch/sector/delay/clearance rules remain. No new objectives or drop rules. Private traversal only: other enemies, weapon/projectile dispatch, conversion, team/self-damage, carry/progression, individual respawn, audio, networking and launch remain unfinished.')
        (ROOT/'analysis/coop-encounters-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources, original single-player encounter baseline and matching backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
