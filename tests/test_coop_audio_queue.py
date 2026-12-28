from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
sources=('src/coop_audio_device.c','include/ssa/coop_audio_device.h','include/ssa/coop_session.h','tests/test_coop_audio_queue.c','tests/test_coop_audio_queue.py')
out=ROOT/'build/native-tests/test_coop_audio_queue'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude',sources[0],sources[3],'-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=60)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-audio-queue-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-07',native=r.stdout.strip(),scope='Real queue implementation with detached session and sink doubles; not gameplay/device execution.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in sources}),indent=2)+'\n')
print(r.stdout.strip())
