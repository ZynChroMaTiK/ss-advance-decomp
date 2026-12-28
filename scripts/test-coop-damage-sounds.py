"""Private hurt cues and native flash gates against single-player ROM PCM."""
from pathlib import Path
import hashlib,json,re,runpy,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
base=runpy.run_path(str(ROOT/'scripts/test-coop-mover-sounds.py'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_damage_sounds.c','src/coop_damage_sounds.inc','src/combat_damage.c','src/palette_effect.c','tests/test_coop_damage_sounds.c','scripts/test-coop-damage-sounds.py','tests/test_coop_damage_sound_capture.c','tests/test_coop_damage_sound_capture.py')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
 subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-mover-sounds.py'),'--audit-only'],check=True)
 p=ROOT/'analysis/coop-damage-sounds-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
 for key in ('source_sha256','executable_sha256','input_sha256'):
  for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale hurt sounds: {n}'
 capture=ROOT/'analysis/coop-damage-sound-capture-validation.json';c=json.loads(capture.read_text());assert c['result']=='pass'
 for n,h in c['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale hurt capture: {n}'
 r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (ROOT/'analysis/coop-mover-sounds-validation.json',capture)};p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current hurt sounds and prior regression evidence')
def main():
 out=ROOT/'build/coop-damage-sounds';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
 packages=[ROOT/f'build/coop-enemy-sounds/enemy-{kind}-{p}.zip' for kind in (11,8) for p in (2,4,16)]+[ROOT/f'build/coop-hazards/hazards-{p}.zip' for p in (2,4,16)]
 exe=native/'ssa_coop_damage_sounds_check.exe'
 with tempfile.TemporaryDirectory(prefix='SSA hurt audio ') as temp:
  result=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=temp,capture_output=True,text=True,timeout=600)
 (out/'native.log').write_text(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
 match=re.search(r'(\d+) observer/weapon cases, (\d+) PCM/quiet comparisons, (\d+) cues, (\d+) weapon flashes, (\d+) guards, (\d+) cancellations, (\d+) overflows',result.stdout);assert match,result.stdout
 cases,steps,cues,flashes,guards,cancels,overflows=map(int,match.groups());assert (cases,steps,guards,cancels,overflows)==(154,98560,924,308,132) and cues and flashes
 r=dict(result='pass',date='2026-12-03',status='entry17 partial; private original hurt sounds',native=result.stdout.strip(),observer_cases=cases,pcm_quiet_comparisons=steps,cues=cues,weapon_flashes=flashes,guards=guards,cancellations=cancels,overflows=overflows,player_counts=[2,4,16],sample_rates=[8000,44100,48000],renderers=['Original','Software','Vulkan'],limitations='CE melee, CF projectiles, environmental lava and actual bomb/Time Strike flash gates. Controlled target health/positions, private void floors and visibility callback overflow fixture. No listening test or uninterrupted playthrough. Impact/projectile/respawn effects, replacements, gameplay music/devices, network and launch remain.',source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,native/'ssa_native_game.exe')},input_sha256={str(p.relative_to(ROOT)):sha(p) for p in packages})
 r['fixture_constraints']='Activate outside128-unit clearance; reset/replenish nearest target and reset enemy position. Strike: god mode while E3 is live, clear target immunity and deferred contact impulse in both worlds to isolate hurt gates from player/contact scheduler phases. Separate combat/Friendly-fire gates retain normal immunity checks.'
 (ROOT/'analysis/coop-damage-sounds-validation.json').write_text(json.dumps(r,indent=2)+'\n');print(result.stdout.strip())
if __name__=='__main__':
 if '--audit-only' in sys.argv:audit()
 else:main()
