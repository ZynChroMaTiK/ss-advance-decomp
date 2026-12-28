"""Native cooperative original consumable pickup contacts and activation."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-pickups':
            pickups=report
            counts=re.search(r'(\d+) observer/map views, (\d+) single-player baseline steps, (\d+) item contacts, (\d+) contention cases, (\d+) owned retry/restock cases',report['native'])
            assert counts and tuple(map(int,counts.groups()))==(44,6160,880,132,3)
            pickups['retry_restock_cases']=int(counts.group(5))
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor'):
        path=ROOT/f'analysis/{name}-validation.json';assert json.loads(path.read_text())['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    pickups['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-pickups-validation.json').write_text(json.dumps(pickups,indent=2)+'\n')
    print('PASS current co-op pickups and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-pickups';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='team pickups Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            family=root/'definitions/family/main.family.json';definition=tool.read_json(family)
            definition['aliases']['SWON']=definition['aliases']['SSAWALL'];family.write_bytes(tool.dump(definition))
            kinds=list(range(36,45))+[46,47]+list(range(54,63))
            for name in ('first','second'):
                # Original E1 contact scans cells, not a radial pickup distance.
                actors=[dict(type=kind,x=offset+1152+256*(i%4),y=offset+128+192*(i//4)) for i,kind in enumerate(kinds)]
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Shared consumable fixture',actors=actors,loadout=dict(health=25,armor=0,weapons=[1,3],selected=3,ammo={'3':17}))
                if name=='second':
                    for actor in actors:actor.update(activateSector=2,afterEvent='ready',afterSwitch='relay',delayTicks=3)
                    obj['gameplay']['switches']=[dict(id='relay',line=0,onTexture='SWON',movers=[])]
                    obj['gameplay']['events']=[dict(id='ready',bounds=[offset+2048,offset,offset+3072,offset+1024])]
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'pickups-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_pickups_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry17 partial: shared original consumables; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],maps_per_profile=2,
            observer_views=44,baseline_steps=6160,item_contacts=880,contention_cases=132,retry_restock_cases=3,consumable_types=20,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private traversal through first fatal tick only. Unsafe lifts, enemies, kill prerequisites and Ankh completion reject. Explicit fresh-entry retry remains available. No death animation, automatic respawn, weapon attacks, combat, carry, progression, audio, co-op network mode, launch UI or showcase.')
        (ROOT/'analysis/coop-pickups-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources, single-player consumable baseline and matching backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
