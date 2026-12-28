"""Actual admitted UDP command relay under strict GCC and sanitizers."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_relay.h','src/coop_relay.c','src/coop_agreement.c','src/coop_lobby.c','src/coop_agreement_internal.h','src/coop_lobby_internal.h','include/ssa/coop_lobby.h','include/ssa/coop_agreement.h','src/coop_commands.c','src/coop_commands_internal.h','include/ssa/coop_commands.h','include/ssa/coop_preview.h','src/net.c','include/ssa/net.h','include/ssa/player_limits.h','tests/net_test_relay.h','tests/test_coop_agreement.c','tests/test_coop_relay.c','tests/test_coop_relay.py')
out=ROOT/'build/native-tests/test_coop_relay'
subprocess.run(['gcc','-std=c11','-O2','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude','src/coop_relay.c','src/coop_agreement.c','src/coop_lobby.c','src/coop_commands.c','src/net.c','tests/test_coop_relay.c','-o',str(out)],cwd=ROOT,check=True)
r=subprocess.run([str(out)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=180)
assert r.returncode==0,r.stdout+r.stderr
(ROOT/'analysis/coop-relay-sanitizer-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-16',native=r.stdout.strip(),scope='Actual relay/admission/command/UDP implementations, synthetic descriptors and clocks, loopback loss/duplication. No native engine, physical LAN or internet claim.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in SOURCES}),indent=2)+'\n')
print(r.stdout.strip())
