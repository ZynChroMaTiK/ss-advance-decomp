"""Private original player sounds, native single-player PCM and quiet-world comparison."""
from pathlib import Path
import hashlib,json,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-ranged.py'))
tool,fixture,polygons,text,coop_compiler,map_source=(base[n] for n in ('tool','fixture','polygons','text','coop_compiler','map_source'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_lifecycle.c','src/coop_player_sounds.c','src/coop_player_sounds.inc','src/coop_music.inc','src/coop_sounds.inc','src/native_game.c','src/native_audio.inc','include/ssa/coop_session.h','tests/test_coop_player_sounds.c','tests/coop_audio_oracle.inc','tests/test_coop_player_sounds_events.inc','tests/test_coop_sound_capture.c','tests/test_coop_sound_capture.py','scripts/test-coop-player-sounds.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
 subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-lifecycle.py'),'--audit-only'],check=True)
 p=ROOT/'analysis/coop-player-sounds-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
 for key in ('source_sha256','executable_sha256'):
  for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale player sounds: {n}'
 capture=ROOT/'analysis/coop-sound-capture-validation.json';check=json.loads(capture.read_text());assert check['result']=='pass'
 for n,h in check['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale capture sanitizer: {n}'
 r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (ROOT/'analysis/coop-lifecycle-validation.json',capture)};p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current player sounds and prior regression evidence')
def main():
 output=ROOT/'build/coop-player-sounds';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
 with tempfile.TemporaryDirectory(prefix='SSA player sounds ') as tmp:
  work=Path(tmp)
  for players in (2,4,16):
   root=work/f'source{players}';offset=20000 if players==16 else 0;plan=fixture(root,players,players!=2,offset)
   source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4);source['sector'][3]['user_ssa_exit']='leave'
   for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
   for name in ('first','second'):
    path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
    actors=[] if name=='first' else [dict(type=7,x=offset+1536,y=offset+900)]
    obj['gameplay']=dict(actors=actors,loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
    path.write_bytes(tool.dump(obj));(root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
   plan_file=work/'plan.json';plan_file.write_bytes(tool.dump(plan));package=output/f'players-{players}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool);packages.append(package)
  packages += [ROOT/f'build/coop-{kind}/{prefix}-{players}.zip' for kind,prefix in (('lifecycle','lifecycle'),('switches','switches')) for players in (2,4,16)]
  exe=native/'ssa_coop_player_sounds_check.exe';r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=600)
  (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
  assert '220 original weapon/observer cases, 52800 PCM/quiet comparisons, 880 guards, 88 event cases, 88 lifecycle cancellations, 44 overflow guards' in r.stdout,r.stdout
  report=dict(weapon_observer_cases=220,weapon_pcm_comparisons=52800,event_pcm_comparisons=23760,event_cases=88,lifecycle_cancellations=88,overflow_guards=44,player_counts=[2,4,16],sample_rates=[8000,44100,48000],renderers=['Original','Software','Vulkan'],limitations='Private original-ROM player effects only. Stationary weapons, god mode and one authored target for Time Strike; controlled pickup/switch positions and void floors. No listening test or uninterrupted playthrough. Enemy/damage/impact/projectile/mover/respawn-effect sounds, replacement banks/devices/network/launch remain.',result='pass',date='2026-11-22',status='entry17 partial; private player SFX',native=r.stdout.strip(),source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')})
  (ROOT/'analysis/coop-player-sounds-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
 if '--audit-only' in sys.argv:audit()
 else:main()
