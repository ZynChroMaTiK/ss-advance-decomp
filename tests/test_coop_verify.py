"""Strict portable digest agreement tests with sanitizers; no native/UDP claim."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_verify.h','src/coop_verify.c','include/ssa/player_limits.h','tests/test_coop_verify.c','tests/test_coop_verify.py')
out=ROOT/'build/native-tests/test_coop_verify'
out.parent.mkdir(exist_ok=True)
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude','src/coop_verify.c','tests/test_coop_verify.c','-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=90)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-verify-sanitizer-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-17',native=r.stdout.strip(),scope='Actual portable digest-agreement component; supplied opaque digests and in-memory reliable handoff. No canonical native state hash, admitted UDP, live owner integration or playable co-op.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in SOURCES}),indent=2)+'\n')
print(r.stdout.strip())
