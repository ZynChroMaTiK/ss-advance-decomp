"""Actual connection owner with detached native/transport service doubles."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_connection.h','src/coop_connection.c','include/ssa/coop_session.h','include/ssa/coop_agreement.h','include/ssa/native_game.h','include/ssa/load_control.h','tests/test_coop_connection_owner.c','tests/test_coop_connection_owner.py')
SOURCES+=('include/ssa/coop_relay.h','include/ssa/coop_commands.h')
out=ROOT/'build/native-tests/test_coop_connection_owner'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude','src/coop_connection.c','tests/test_coop_connection_owner.c','-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=90)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-connection-owner-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-16',native=r.stdout.strip(),scope='Actual frozen/live owner with detached native-session, agreement and relay doubles. Ownership/reentry/exact-once/postcondition/terminal cleanup checks; not native gameplay or network execution.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in SOURCES}),indent=2)+'\n')
print(r.stdout.strip())
