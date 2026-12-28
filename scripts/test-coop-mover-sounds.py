"""Original mover callback-phase audio versus a native single-player PCM oracle."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-enemy-sounds.py'))
tool,fixture,polygons,text,coop_compiler,map_source=(base[n] for n in ('tool','fixture','polygons','text','coop_compiler','map_source'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_mover_sounds.c','src/coop_mover_sounds.inc','src/sector_movers.c','tests/test_coop_mover_sounds.c','scripts/test-coop-mover-sounds.py','tests/test_coop_mover_sound_capture.c','tests/test_coop_mover_sound_capture.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
 subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-enemy-sounds.py'),'--audit-only'],check=True)
 p=ROOT/'analysis/coop-mover-sounds-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
 for key in ('source_sha256','executable_sha256'):
  for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale mover sounds: {n}'
 capture=ROOT/'analysis/coop-mover-sound-capture-validation.json';c=json.loads(capture.read_text());assert c['result']=='pass'
 for n,h in c['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale mover capture: {n}'
 r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (ROOT/'analysis/coop-enemy-sounds-validation.json',capture)};p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current mover sounds and prior regression evidence')
def main():
 out=ROOT/'build/coop-mover-sounds';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
 packages=[ROOT/f'build/coop-movers/movers-{p}.zip' for p in (2,4,16)]
 with tempfile.TemporaryDirectory(prefix='SSA mover sounds ') as temp:
  work=Path(temp)
  for players in (2,4,16):
   root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
   xs=[0]+list(range(1024,4225,128));source=polygons([[(a,0),(a,1024),(b,1024),(b,0)] for a,b in zip(xs,xs[1:])],ceilings=[384]*26);source['sector'][25]['user_ssa_exit']='leave'
   for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
   for name in ('first','second'):
    path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
    obj['gameplay']=dict(actors=[],movers=[dict(sector=i+1,kind='lift',lower=0,upper=8,speed=4,waitTicks=30+(i%3 if name=='second' else 0)) for i in range(8 if players==2 else 16 if players==4 else 25)])
    path.write_bytes(tool.dump(obj));(root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
   plan_file=work/'plan.json';plan_file.write_bytes(tool.dump(plan));package=out/f'capacity-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool);packages.append(package)
  exe=native/'ssa_coop_mover_sounds_check.exe';r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
  (out/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
  match=re.search(r'(\d+) observer/map cases, (\d+) PCM/quiet comparisons, (\d+) endpoints, (\d+) loop observations, (\d+) guards, (\d+) cancellations, (\d+) maximum native commands',r.stdout);assert match,r.stdout
  cases,steps,ends,loops,guards,cancels,maximum=map(int,match.groups());assert (cases,steps,guards,cancels)==(88,45056,704,176) and ends and loops and maximum>100
  report=dict(result='pass',date='2026-12-03',status='entry17 partial; private original mover audio',native=r.stdout.strip(),observer_cases=cases,pcm_quiet_comparisons=steps,endpoints=ends,loop_observations=loops,guards=guards,cancellations=cancels,maximum_native_commands=maximum,player_counts=[2,4,16],profiles=['BSP','convex','wide convex'],sample_rates=[8000,44100,48000],renderers=['Original','Software','Vulkan'],limitations='Original door/lift sounds only; callback snapshots and final sync. Controlled player placement and private void floors, not a listening test or uninterrupted playthrough. Remaining damage/projectile/respawn audio, replacement bank/device/network/launch remain.',source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')})
  (ROOT/'analysis/coop-mover-sounds-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
 if '--audit-only' in sys.argv:audit()
 else:main()
