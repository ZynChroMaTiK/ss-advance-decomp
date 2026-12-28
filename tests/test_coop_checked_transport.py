"""Real v4 network stack and owner with a detached native-session fixture."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
parts=['src/coop_checked.c','src/coop_verify.c','src/coop_agreement.c','src/coop_lobby.c','src/coop_commands.c','src/net.c','tests/test_coop_checked_transport.c']
parts.extend(['src/pc_input.c','src/coop_audio_device.c'])
sources=parts+['tests/test_coop_checked_transport.py','tests/net_test_relay.h','src/coop_agreement_internal.h','src/coop_lobby_internal.h','include/ssa/coop_lobby.h','src/coop_commands_internal.h','src/coop_checked_frame.inc','include/ssa/pc_input.h']
sources+=['include/ssa/'+name+'.h' for name in ('coop_checked','coop_verify','coop_agreement','coop_connection','coop_commands','coop_digest','coop_session','coop_preview','native_game','net','player_limits')]
sources+=['src/coop_transition_internal.h','src/coop_checked_transition.inc']
sources+=['src/coop_checked_audio.inc','include/ssa/coop_audio_device.h']
exe=ROOT/'build/native-tests/test_coop_checked_transport'
exe.parent.mkdir(exist_ok=True,parents=True)
subprocess.run(['gcc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-Iinclude',*parts,'-o',str(exe)],cwd=ROOT,check=True)
r=subprocess.run([str(exe)],cwd=ROOT,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),capture_output=True,text=True,timeout=180)
assert r.returncode==0,r.stdout+r.stderr
assert '64 teams, 2574 synthetic steps, 405 terminal peers, 14 protocol rejects, 562 closed worlds' in r.stdout
print(r.stdout.strip())
report=dict(result='pass',native=r.stdout.strip(),scope='GCC ASan/UBSan and leak checks. Actual checked owner, UDP, admission, digest agreement, transition voting and command sequencing. Synthetic native session, staging, descriptor, clock and digest. All roster sizes 2 through 16, withheld host, loss, duplication, fatal, mismatch, local digest failure, malformed and early traffic. Two-player staging failure, disagreement, timeout and departure.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in sources})
(ROOT/'analysis/coop-checked-transport-validation.json').write_text(json.dumps(report,indent=2)+'\n')
