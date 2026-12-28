"""Private co-op atomic campaign advancement and accepted-entry retry."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-advance','coop-exits','coop-knockback','coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-advance':
            current=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale advancement source: {filename}'
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor'):
        path=ROOT/f'analysis/{name}-validation.json';assert json.loads(path.read_text())['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    path=ROOT/'analysis/native-combat-runtime-validation.json';legacy=json.loads(path.read_text())
    assert legacy['maps']==16 and legacy['assertions']>=26435
    for name,digest in legacy['source_sha256'].items():
        assert hashlib.sha256((ROOT/'src'/name).read_bytes()).hexdigest()==digest,f'Stale sanitizer source: {name}'
    evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('native-pickup-runtime','native-enemy-ranged','native-player-runtime','native-enemy-control-runtime'):
        path=ROOT/f'analysis/{name}-validation.json';legacy=json.loads(path.read_text())
        for filename,digest in legacy['source_sha256'].items():
            source=ROOT/filename if '/' in filename else ROOT/'src'/filename
            assert hashlib.sha256(source.read_bytes()).hexdigest()==digest,f'Stale {name} source: {filename}'
        if name=='native-pickup-runtime':
            assert legacy['maps']==16 and legacy['asan_ubsan_assertions']>=10015
            for filename,digest in legacy['fixture_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale pickup fixture: {filename}'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    current['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-advance-validation.json').write_text(json.dumps(current,indent=2)+'\n')
    print('PASS current co-op campaign advancement and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-advance';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team advance ') as tmp:
        work=Path(tmp)
        for players,carry,unsupported in [(p,c,False) for c in (False,True) for p in (2,4,16)]+[(2,True,True)]:
            root=work/f'source{players}-{carry}-{unsupported}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            campaign=root/'definitions/campaign/main.campaign.json';definition=tool.read_json(campaign);definition['inventoryCarry']=carry;campaign.write_bytes(tool.dump(definition))
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for start in plan['maps']['campaign:map/second'][1:]:start['x']+=64
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Owned team advancement',actors=[],exit='sector',loadout=dict(health=123,armor=40,weapons=[1,3],selected=3,ammo={'3':20}))
                if name=='second':
                    obj['gameplay'].update(actors=[dict(type=48,x=offset+1536,y=offset+512)],exit='ankh',loadout=dict(health=145,armor=55,weapons=[1,6],selected=6,ammo={'6':11}))
                    if unsupported:obj['gameplay']['actors'].append(dict(type=15,x=offset+2560,y=offset+800))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}-{carry}-{unsupported}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'advance-{players}-{carry}-{unsupported}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_advance_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=420)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        assert '44 observer/campaign cases, 44 single-player inventory baselines, 44 atomic advances, 44 accepted-entry retries, 44 terminal completions, 220 cancellations, 6 construction failures' in r.stdout
        assert '44 friendly-fire policy lifecycle cases and 176 policy cancellations' in r.stdout
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: explicit atomic advancement, carry/reset and accepted-entry retry; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],inventory_policies=['reset','carry'],maps_per_campaign=2,
            observer_cases=44,single_player_inventory_baselines=44,advances=44,retries=44,terminal_completions=44,cancellations=220,construction_failures=6,unsupported_destination_rejections=2,friendly_fire_lifecycle_cases=44,policy_cancellations=176,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_session.c','src/coop_motion.c','src/coop_pickups.c','src/coop_weapons.c','include/ssa/coop_session.h',
                'src/campaign_preview.c','src/weapon_progress.c','src/weapon_select.c','tests/test_coop_advance.c','scripts/test-coop-advance.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private explicit session operations only; no automatic exit, progression UI, team vote, network admission/messages, saves or new objectives. Honor existing carry/reset inventory policy, shared score and per-player view; no completion bonuses or journal presentation. Other enemy/fire/projectile/individual-lifecycle/audio gaps remain. Controlled inventory/pending-queue/player-position and test-owned ROM/void-floor fault injection, not a full uninterrupted campaign playthrough.')
        (ROOT/'analysis/coop-advance-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources, single-player inventory policy baselines and matching backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
