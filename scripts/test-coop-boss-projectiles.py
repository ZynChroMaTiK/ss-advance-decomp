"""Private boss projectile components; does not admit boss campaigns or summon scripts."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-ranged.py'))
tool,fixture,polygons,text,coop_compiler,sprite_editor,map_source=(base[n] for n in ('tool','fixture','polygons','text','coop_compiler','sprite_editor','map_source'))
SOURCES=base['SOURCES']+('tests/test_coop_boss_projectiles.c','scripts/test-coop-boss-projectiles.py','src/enemy_boss.c','src/combat_runtime_internal.h','tests/test_enemy_boss_runtime.c','tests/test_boss_projectiles.c')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-ranged.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-boss-projectiles-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
    for name,digest in report['source_sha256'].items():assert sha(ROOT/name)==digest,f'Stale boss projectile source: {name}'
    for name,digest in report['executable_sha256'].items():assert sha(ROOT/name)==digest,f'Stale boss projectile executable: {name}'
    report['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (ROOT/'analysis/coop-ranged-validation.json',ROOT/'analysis/native-projectile-runtime-validation.json')}
    path.write_text(json.dumps(report,indent=2)+'\n');print('PASS current co-op boss projectile components and prior regression evidence')
def main():
    output=ROOT/'build/coop-boss-projectiles';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA boss shots ') as tmp:
        work=Path(tmp)
        for kind,players in ((kind,p) for kind in (15,14) for p in (2,4,16)):
            root=work/f'source{kind}-{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
            source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
            source['sector'][3]['user_ssa_exit']='leave'
            for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
            for name in ('first','second'):
                obj=tool.read_json(root/f'definitions/map/{name}.map.json')
                obj['gameplay']=dict(title='Original boss projectile component',actors=[dict(type=kind,x=offset+1536,y=offset+512)],loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
                (root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
                (root/f'definitions/map/{name}.map.json').write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{kind}-{players}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'boss-{kind}-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_boss_projectiles_check.exe'
        result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
        (output/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        match=re.search(r'(\d+) observer cases, (\d+) single-player component steps, (\d+) child observations, (\d+) damage ticks, (\d+) source lifetime cases, (\d+) guards, (\d+) boss immunity cases, (\d+) full pools',result.stdout)
        assert match,result.stdout
        views,steps,children,hits,lifetimes,guards,immunities,pools=map(int,match.groups())
        assert (views,steps,lifetimes,guards,immunities,pools)==(44,21120,88,308,88,6) and children>0 and hits>0
        originals={}
        for name in ('ssa_native_boss_check','ssa_native_boss_projectile_check'):
            checked=subprocess.run([str(native/(name+'.exe')),str(ROOT/'orig/SSA.gba')],cwd=work,capture_output=True,text=True,timeout=600)
            (output/(name+'.log')).write_text(checked.stdout+checked.stderr);assert checked.returncode==0,checked.stdout+checked.stderr
            originals[name]=json.loads(checked.stdout);assert originals[name]['result']=='pass'
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-22',status='entry17 partial: boss projectile components only;17/18 delivered',native=result.stdout.strip(),
            observer_cases=views,component_steps=steps,child_observations=children,damage_ticks=hits,source_lifetime_cases=lifetimes,guards=guards,boss_immunity_cases=immunities,full_pool_cases=pools,friendly_fire_policies=[False,True],
            profiles=['BSP','convex','wide convex'],players=[2,4,16],boss_types=['D7','D8'],projectile_types=['6A'],renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,windows_original_regressions=originals,
            source_sha256={name:sha(ROOT/name) for name in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_boss_check.exe',native/'ssa_native_boss_projectile_check.exe',native/'ssa_native_game.exe')},
            limitations='Component composition, not accepted co-op traversal. Genuine original boss launch stops before summoning. Independent single-player projectile execution and animation; no full campaign scheduler comparison. Lifetime fixtures park shots, set split/expiry clocks, explicitly release shooter/parent and reuse shooter slot through a genuinely fired player rocket. Capacity fixtures fill the native pool with directly created boss shots and test skipped children/released capacity. No boss wave policy, full boss lifecycle, network or playable campaign claim.')
        (ROOT/'analysis/coop-boss-projectiles-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
