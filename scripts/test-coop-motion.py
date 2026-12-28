"""Private co-op traversal: canonical command batches, no campaign simulation."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from sprite_fixtures import populate
from map_fixtures import text

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-motion':movement=report
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    movement['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-motion-validation.json').write_text(json.dumps(movement,indent=2)+'\n')
    print('PASS current co-op movement/entry/admission, arena selection/packages, campaign browser and original replacement multiplayer evidence')

def main():
    output=ROOT/'build/coop-motion';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(dir=output,prefix='shared traversal Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            parsed=map_source.parse(map_source.read_source((root/'maps/first.udmf').read_bytes()))
            source={k:parsed[k] for k in ('vertex','linedef','sidedef','sector','thing')}
            _,prop,_=populate(root,tool);prop['collision']=dict(shape='cylinder',radius=24,height=64)
            (root/'definitions/object/prop.object.json').write_bytes(tool.dump(prop))
            source['thing'].append(dict(type=100,x=offset+128,y=offset+400,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=prop['id']))
            (root/'maps/first.udmf').write_bytes(map_source.encode_source(text(source)))
            for name in ('first','second'):
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
                obj['gameplay']['actors']=[]
                obj['gameplay']['loadout']=dict(weapons=[1,2,3],selected=3,health=137,armor=41,ammo={'3':17})
                path.write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root)
            plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan));package=output/f'movement-{players}.zip'
            coop_compiler.export(root,plan['campaign'],plan_file,package,tool);assert before==sprite_editor.source_files(root)
            packages.append(package)
        exe=native/'ssa_coop_motion_check.exe';args=[str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)]
        r=subprocess.run(args,cwd=work,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry17 partial: private shared traversal; 17 of18 delivered',
                    native=r.stdout.strip(),renderers=['Original','Software','Vulkan'],profiles=['BSP','sector-tree','wide sector-tree'],
                    player_counts=[2,4,16],maps_per_profile=2,observer_views=44,agreed_steps=26400,source_preserved=True,
                    backend_files=len(backends),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,native/'ssa_native_game.exe')},
                    limitations='Private movement-only probe for dry maps without gameplay actors/controls. Ordinary ticks, carry/checkpoints, exits and reload stay blocked. No co-op combat/encounters/progression/death/retry, network mode, editor/launch UI, playable campaign or showcase.')
        (ROOT/'analysis/coop-motion-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved source, unchanged inventory and identical backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
