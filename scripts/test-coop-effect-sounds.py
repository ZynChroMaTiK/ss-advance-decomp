"""Private detached effect cues against original single-player callbacks."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-damage-sounds.py'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_effect_sounds.c','src/coop_effect_sounds.inc','src/particle_create.c','src/entity_pool.c','include/ssa/particle_create.h','include/ssa/entity_pool.h','src/coop_respawn.inc','tests/test_coop_effect_sounds.c','scripts/test-coop-effect-sounds.py','tests/test_coop_effect_sound_capture.c','tests/test_coop_effect_sound_capture.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
 subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-damage-sounds.py'),'--audit-only'],check=True)
 p=ROOT/'analysis/coop-effect-sounds-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
 for key in ('source_sha256','executable_sha256','input_sha256'):
  for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale effect sounds: {n}'
 capture=ROOT/'analysis/coop-effect-sound-capture-validation.json';c=json.loads(capture.read_text());assert c['result']=='pass'
 for n,h in c['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale effect capture: {n}'
 r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (ROOT/'analysis/coop-damage-sounds-validation.json',capture)};p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current effect sounds and prior regression evidence')
def main():
 out=ROOT/'build/coop-effect-sounds';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
 packages=[ROOT/f'build/coop-player-sounds/players-{p}.zip' for p in (2,4,16)]+[ROOT/f'build/coop-enemy-sounds/enemy-{kind}-{p}.zip' for kind in (8,5,16) for p in (2,4,16)]+[ROOT/f'build/coop-lifecycle/lifecycle-{p}.zip' for p in (2,4,16)]
 exe=native/'ssa_coop_effect_sounds_check.exe'
 with tempfile.TemporaryDirectory(prefix='SSA effect audio ') as temp:
  result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=temp,capture_output=True,text=True,timeout=600)
 (out/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
 match=re.search(r'(\d+) observer/weapon cases, (\d+) PCM/quiet comparisons, (\d+) cues, (\d+) guards, (\d+) cancellations, (\d+) overflows, (\d+) requested respawns',result.stdout);assert match,result.stdout
 cases,steps,cues,guards,cancels,overflows,respawns=map(int,match.groups());assert (cases,steps,guards,cancels,overflows,respawns)==(308,197120,1848,396,286,22) and cues
 r=dict(result='pass',date='2026-12-03',status='entry17 partial; private detached original effect sounds',native=result.stdout.strip(),observer_cases=cases,pcm_quiet_comparisons=steps,cues=cues,guards=guards,cancellations=cancels,overflows=overflows,respawns=respawns,player_counts=[2,4,16],sample_rates=[8000,44100,48000],renderers=['Original','Software','Vulkan'],limitations='Original impact/particle cue selection on detached storage with free gameplay-slot check; no cosmetic actor allocation or lifetime. Independent native-SP scheduler also suppresses visual particles. Controlled nearest target/player placement and god mode; private fatal floors and callback floods. No listening test, combined device playback or uninterrupted campaign. Replacement banks, gameplay music/devices, network and launch remain.',source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')},input_sha256={str(p.relative_to(ROOT)):sha(p) for p in packages})
 r.update(advances=88,final_completions=308,scope='Original detached effect audio only; gameplay actor pool and visual particles unchanged.')
 (ROOT/'analysis/coop-effect-sounds-validation.json').write_text(json.dumps(r,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
 if '--audit-only' in sys.argv:audit()
 else:main()
