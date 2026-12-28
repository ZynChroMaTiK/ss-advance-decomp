from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/native-tests/test_coop_effect_sound_capture'
sources=('src/coop_effect_sounds.c','src/particle_create.c','src/entity_pool.c','tests/test_coop_effect_sound_capture.c')
evidence=sources+('src/coop_effect_sounds.inc','src/coop_internal.h','include/ssa/native_game.h','include/ssa/coop_session.h','tests/test_coop_effect_sound_capture.py')
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude',*sources,'-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out),str(ROOT/'orig/SSA.gba')],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),timeout=60);assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-effect-sound-capture-validation.json').write_text(json.dumps(dict(result='pass',native=r.stdout.strip(),source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in evidence}),indent=2)+'\n');print(r.stdout.strip())
