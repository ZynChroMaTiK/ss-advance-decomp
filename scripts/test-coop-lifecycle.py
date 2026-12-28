"""Private individual death and explicit inventory-preserving respawn."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-ranged.py'))
tool,fixture,polygons,text,coop_compiler,map_source=(base[n] for n in ('tool','fixture','polygons','text','coop_compiler','map_source'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_lifecycle.c','src/coop_respawn.inc','src/player_lifecycle.c','src/pickup_runtime.c','include/ssa/coop_session.h','include/ssa/player_lifecycle.h','tests/test_coop_lifecycle.c','scripts/test-coop-lifecycle.py','tests/test_player_death_wait.c','tests/test_player_death_wait.py','tests/test_player_lifecycle_rom.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-boss.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-lifecycle-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for key in ('source_sha256','executable_sha256'):
        for n,h in report[key].items():assert sha(ROOT/n)==h,f'Stale lifecycle evidence: {n}'
    for name in ('player-death-wait','native-player-gameplay'):
        value=json.loads((ROOT/f'analysis/{name}-validation.json').read_text())
        for n,h in value['source_sha256'].items():assert sha(ROOT/n if '/' in n else ROOT/'src'/n)==h,f'Stale {name}: {n}'
    original=json.loads((ROOT/'analysis/native-player-lifecycle-validation.json').read_text());assert original['source_sha256']==sha(ROOT/'src/player_lifecycle.c') and original['rom_comparisons']==10494
    report['regression_evidence_sha256']={f'analysis/{n}-validation.json':sha(ROOT/f'analysis/{n}-validation.json') for n in ('coop-boss','player-death-wait','native-player-gameplay','native-player-lifecycle')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op lifecycle, original death/respawn, sanitizers and prior regression evidence')
def main():
    output=ROOT/'build/coop-lifecycle';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA individual lifecycle ') as tmp:
        work=Path(tmp)
        for players in (2,4,16):
            root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4);source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
                obj['gameplay']=dict(actors=[dict(type=36,x=offset+2800,y=offset+800)],loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
                path.write_bytes(tool.dump(obj));(root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
            plan_file=work/'plan.json';plan_file.write_bytes(tool.dump(plan));package=output/f'lifecycle-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool);packages.append(package)
        packages += [ROOT/f'build/coop-boss/boss-{kind}-{players}.zip' for kind in (15,14) for players in (2,4,16)]
        assert all(p.is_file() for p in packages),'Run test-coop-boss.py to generate the bound boss fixtures first'
        exe=native/'ssa_coop_lifecycle_check.exe';result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        match=re.search(r'(\d+) views, (\d+) survivor steps, (\d+) respawns, (\d+) guards, (\d+) wipes/retries, (\d+) advances, (\d+) combat deaths',result.stdout);assert match,result.stdout
        views,steps,respawns,guards,wipes,advances,combat_deaths=map(int,match.groups());assert (views,steps,respawns,guards,wipes,advances,combat_deaths)==(44,28688,44,528,44,22,6)
        report=dict(result='pass',date='2026-11-22',status='entry17 partial; private individual lifecycle',native=result.stdout.strip(),player_counts=[2,4,16],profiles=['BSP','convex','wide convex'],renderers=['Original','Software','Vulkan'],respawn_policy='Requested authored start, current weapons/ammo retained, original health100/armor0; total wipe requires retry',source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')},limitations='Controlled private void-floor deaths and direct placement, modified inventory/pending acquisitions, headroom/occupant blocking, original D7/D8 projectile fatalities. No uninterrupted playthrough or network launch. Existing first-fatal probe remains default; explicit lifecycle opt-in required.')
        (ROOT/'analysis/coop-lifecycle-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
