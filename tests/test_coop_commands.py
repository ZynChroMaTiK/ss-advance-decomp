"""Portable strict/sanitized private command round tests; no network/world claim."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_commands.h','src/coop_commands.c','include/ssa/coop_preview.h','include/ssa/player_limits.h','tests/test_coop_commands.c','tests/test_coop_commands.py')
SOURCES+=('src/coop_commands_internal.h',)
out=ROOT/'build/native-tests/test_coop_commands'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude','src/coop_commands.c','tests/test_coop_commands.c','-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=90)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-commands-sanitizer-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-16',native=r.stdout.strip(),scope='Actual portable command sequencer, in-memory reliable-message handoff and controlled fault cases. No admission, UDP, native simulation or device execution.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in SOURCES}),indent=2)+'\n')
print(r.stdout.strip())
