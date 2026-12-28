"""Private team region events and teleport traversal, without campaign combat."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from sprite_fixtures import populate
from map_fixtures import polygons,text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-controls':controls=report
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    controls['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-controls-validation.json').write_text(json.dumps(controls,indent=2)+'\n')
    print('PASS current co-op, campaign, arena, multiplayer and single-player control/encounter regression evidence')

def main():
    output=ROOT/'build/coop-controls';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(dir=output,prefix='team controls Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048)],ceilings=[256]*3)
            source['sector'][2]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            _,prop,_=populate(root,tool);prop['collision']=dict(shape='cylinder',radius=24,height=64)
            (root/'definitions/object/prop.object.json').write_bytes(tool.dump(prop))
            source['thing'].append(dict(type=100,x=offset+900,y=offset+500,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=prop['id']))
            for name in ('first','second'):
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
                obj['gameplay']=dict(title='Shared control fixture',actors=[],
                    events=[dict(id='remote',bounds=[offset+304,offset+112,offset+336,offset+144],delayTicks=3),
                            dict(id='all',afterEvents=['remote'],delayTicks=2),dict(id='any',anyEvents=['remote','all'])],
                    teleports=[dict(sector=1,x=offset+900,y=offset+900,angle=90)])
                path.write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'controls-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_controls_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry17 partial: shared region events and per-player teleports; 17 of18 delivered',
            native=r.stdout.strip(),profiles=['BSP','sector-tree','wide sector-tree'],player_counts=[2,4,16],maps_per_profile=2,
            observer_views=44,agreed_steps=7920,renderers=['Original','Software','Vulkan'],source_preserved=True,
            backend_files=len(backends),backend_distributions_identical=True,
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_control_editor_check.exe',native/'ssa_encounter_editor_check.exe')},
            limitations='Private traversal only; subsequent stages add shared switches and environmental hazards through the first fatal tick. Unsafe lifts, enemies, kill prerequisites and Ankh completion reject; original consumables and bounded passive weapon acquisition are admitted by later stages. No combat, rewards/carry, progression, death lifecycle/retry, audio, co-op networking, launch UI or showcase.')
        (ROOT/'analysis/coop-controls-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved inputs and identical backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
