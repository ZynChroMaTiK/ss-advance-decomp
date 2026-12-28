"""Frozen co-op world construction, all observer slots and renderer checks."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor,map_source
from test_coop_compiler import fixture
from sprite_fixtures import populate
from map_fixtures import text

def main():
    output=ROOT/'build/coop-entry';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(dir=output,prefix='frozen team Ω ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            parsed=map_source.parse(map_source.read_source((root/'maps/first.udmf').read_bytes()))
            source={k:parsed[k] for k in ('vertex','linedef','sidedef','sector','thing')}
            _,prop,_=populate(root,tool);prop['collision']=dict(shape='cylinder',radius=24,height=64)
            (root/'definitions/object/prop.object.json').write_bytes(tool.dump(prop))
            source['thing'].append(dict(type=100,x=offset+900,y=offset+900,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=prop['id']))
            (root/'maps/first.udmf').write_bytes(map_source.encode_source(text(source)))
            path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
            obj['gameplay']['loadout']=dict(weapons=[1,2,3],selected=3,health=137,armor=41,ammo={'3':17})
            path.write_bytes(tool.dump(obj));before=sprite_editor.source_files(root)
            plan_file=work/f'plan{players}.json';plan_file.write_bytes(tool.dump(plan));package=output/f'entry-{players}.zip'
            coop_compiler.export(root,plan['campaign'],plan_file,package,tool);assert before==sprite_editor.source_files(root)
            packages.append(package)
        exe=native/'ssa_coop_entry_check.exe';args=[str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)]
        r=subprocess.run(args,cwd=work,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry17 partial: frozen shared-world construction; 17 of18 delivered',
                    native=r.stdout.strip(),renderers=['Original','Software','Vulkan'],profiles=['BSP','sector-tree','wide sector-tree'],
                    player_counts=[2,4,16],maps_per_profile=2,observer_views=44,source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,native/'ssa_native_game.exe')},
                    limitations='Private tick-zero entry only. All ordinary ticks, carry/checkpoint and live reload reject. No shared simulation, combat/progression/death/retry, co-op transport, editor/launch controls, playable session or showcase.')
        (ROOT/'analysis/coop-entry-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS exact admitted slots, unchanged single-player baseline, all observer views, owned worlds and frozen-state guards')
if __name__=='__main__':main()
