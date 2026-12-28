"""Strict portable admission/UDP sanitizer gate; no native gameplay claim."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_agreement.h','src/coop_agreement.c','src/coop_lobby.c','src/net.c','include/ssa/net.h','include/ssa/player_limits.h','tests/net_test_relay.h','tests/test_coop_agreement.c','tests/test_coop_agreement.py')
SOURCES+=('src/coop_agreement_internal.h','src/coop_lobby_internal.h','include/ssa/coop_lobby.h',)
out=ROOT/'build/native-tests/test_coop_agreement'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude','src/coop_agreement.c','src/coop_lobby.c','src/net.c','tests/test_coop_agreement.c','-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=90)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-agreement-sanitizer-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-07',native=r.stdout.strip(),scope='Actual admission state machine and UDP sockets with synthetic descriptors, lossy loopback relay and controlled monotonic clocks; no native gameplay, physical LAN or internet test.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in SOURCES}),indent=2)+'\n')
print(r.stdout.strip())
