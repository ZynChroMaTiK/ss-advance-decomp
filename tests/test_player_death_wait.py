from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1];output=ROOT/'build/native-tests';output.mkdir(exist_ok=True)
sources=('src/player_lifecycle.c','include/ssa/player_lifecycle.h','tests/test_player_death_wait.c','tests/test_player_death_wait.py')
exe=output/'test_player_death_wait'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-I',str(ROOT/'include'),str(ROOT/sources[0]),str(ROOT/sources[2]),'-o',str(exe)],check=True)
result=subprocess.run([str(exe)],capture_output=True,text=True,timeout=60,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'));assert result.returncode==0,result.stdout+result.stderr
report=dict(result='pass',native=result.stdout.strip(),source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in sources})
(ROOT/'analysis/player-death-wait-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(result.stdout.strip())
