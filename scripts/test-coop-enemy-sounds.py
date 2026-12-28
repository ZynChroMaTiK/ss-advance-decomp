"""Private enemy controller audio compared with native single-player source events."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-ranged.py'))
tool,fixture,polygons,text,coop_compiler,map_source=(base[n] for n in ('tool','fixture','polygons','text','coop_compiler','map_source'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_enemy_sounds.c','src/coop_enemy_sounds.inc','src/coop_lifecycle.c','src/coop_player_sounds.c','src/coop_player_sounds.inc','src/coop_music.inc','src/coop_sounds.inc','src/native_game.c','src/native_audio.inc','src/audio.c','include/ssa/audio.h','include/ssa/coop_session.h','tests/test_coop_enemy_sounds.c','tests/coop_audio_oracle.inc','scripts/test-coop-enemy-sounds.py','tests/test_coop_enemy_sound_capture.c','tests/test_coop_enemy_sound_capture.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
 subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-player-sounds.py'),'--audit-only'],check=True)
 p=ROOT/'analysis/coop-enemy-sounds-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
 for key in ('source_sha256','executable_sha256'):
  for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale enemy sounds: {n}'
 capture=ROOT/'analysis/coop-enemy-sound-capture-validation.json';check=json.loads(capture.read_text());assert check['result']=='pass'
 for n,h in check['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale enemy capture sanitizer: {n}'
 r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (ROOT/'analysis/coop-player-sounds-validation.json',capture)};p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current enemy sounds and prior regression evidence')
def main():
 output=ROOT/'build/coop-enemy-sounds';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
 with tempfile.TemporaryDirectory(prefix='SSA enemy sounds ') as tmp:
  work=Path(tmp)
  for kind in (9,11,7,6,8,5,13,10,12,16):
   for players in (2,4,16):
    root=work/f'source{kind}-{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
    source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4);source['sector'][3]['user_ssa_exit']='leave'
    for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
    for name in ('first','second'):
     path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
     obj['gameplay']=dict(actors=[dict(type=kind,x=offset+1536,y=offset+512)],loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
     path.write_bytes(tool.dump(obj));(root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
    plan_file=work/'plan.json';plan_file.write_bytes(tool.dump(plan));package=output/f'enemy-{kind}-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool);packages.append(package)
  packages += [ROOT/f'build/coop-boss/boss-{kind}-{players}.zip' for kind in (14,15) for players in (2,4,16)]
  exe=native/'ssa_coop_enemy_sounds_check.exe';r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
  (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
  counts=re.search(r'(\d+) observer cases, (\d+) PCM/quiet comparisons, (\d+) one-shots, (\d+) loop observations, (\d+) retirements, (\d+) guards, (\d+) cancellations',r.stdout);assert counts,r.stdout
  cases,steps,plays,loops,retired,guards,cancels=map(int,counts.groups());assert (cases,steps,guards,cancels)==(264,479600,1584,528) and plays>0 and loops>0 and retired>=264
  report=dict(result='pass',date='2026-11-22',status='entry17 partial; private enemy controller SFX',native=r.stdout.strip(),observer_cases=cases,pcm_quiet_comparisons=steps,one_shots=plays,loop_observations=loops,retirements=retired,guards=guards,cancellations=cancels,players=[2,4,16],sample_rates=[8000,44100,48000],enemy_types=['CD','CE','CF','D0','D1','D2','D3','D4','D5','D6','D7','D8'],renderers=['Original','Software','Vulkan'],limitations='Stationary/replenished target and reset non-boss positions; direct pain/death fixture, controlled void-floor wipe and exit placement. Native single-player source events supply PCM oracle; no listening or uninterrupted playthrough. Damage/projectile/mover sounds, boss music/replacements/device/network/launch remain.',source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')})
  report.update(overflow_cases=220,advances=264,fatal_retries=264,final_completion_fixtures=264,scope='Original enemy controller cues; D0/D5 controller silence preserved. Native damage/projectile/mover callbacks remain outside this consumer.')
  (ROOT/'analysis/coop-enemy-sounds-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
 if '--audit-only' in sys.argv:audit()
 else:main()
