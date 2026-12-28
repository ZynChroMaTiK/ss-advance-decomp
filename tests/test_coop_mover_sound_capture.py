from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/native-tests/test_coop_mover_sound_capture'
sources=('src/coop_mover_sounds.c','src/coop_internal.h','include/ssa/native_game.h','tests/test_coop_mover_sound_capture.c','tests/test_coop_mover_sound_capture.py','src/coop_mover_sounds.inc','include/ssa/coop_session.h','include/ssa/audio.h','include/ssa/map_assets.h')
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude',sources[0],sources[3],'-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'),timeout=60);assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-mover-sound-capture-validation.json').write_text(json.dumps(dict(result='pass',native=r.stdout.strip(),source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in sources}),indent=2)+'\n');print(r.stdout.strip())
