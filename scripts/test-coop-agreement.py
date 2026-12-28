"""Private co-op agreement: native descriptor snapshots and local UDP admission."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_agreement.h','src/coop_agreement.c','src/coop_agreement_session.c','src/preview_digest.h','include/ssa/coop_session.h','src/coop_session.c','src/coop_preview.c','src/net.c','include/ssa/net.h','include/ssa/player_limits.h','tests/net_test_relay.h','tests/test_coop_agreement.c','tests/test_coop_agreement_session.c','tests/test_coop_agreement.py','scripts/test-coop-agreement.py','CMakeLists.txt')
SOURCES+=('src/arena_session.c','include/ssa/arena_session.h','include/ssa/multiplayer_content.h','tests/test_net.c','tests/audit_net_admission.c','tests/test_arena_session.c','tests/test_multiplayer_content.c')
SOURCES+=('src/coop_agreement_internal.h',)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-audio-device.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-agreement-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale agreement evidence: {n}'
    p=ROOT/'analysis/coop-agreement-sanitizer-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale agreement sanitizer: {n}'
    r['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (p,ROOT/'analysis/coop-audio-device-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current co-op agreement, sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-agreement';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    packages=[ROOT/f'build/coop-audio-device/output-{bank}-{players}.zip' for bank in range(3) for players in range(3)]
    inputs={p:sha(p) for p in packages+[ROOT/'orig/SSA.gba']}
    exe=native/'ssa_coop_agreement_check.exe';session=native/'ssa_coop_agreement_session_check.exe'
    r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=90);(out/'network.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    assert '334 cases, 44 matched players' in r.stdout,r.stdout
    results=[]
    for bank in range(3):
        q=subprocess.run([str(session),str(ROOT/'orig/SSA.gba'),*map(str,packages[bank*3:bank*3+3])],capture_output=True,text=True,timeout=180)
        (out/f'native-{bank}.log').write_text(q.stdout+q.stderr);assert q.returncode==0,q.stdout+q.stderr
        assert '44 observer/rule cases, 220 guards' in q.stdout,q.stdout;results.append(q.stdout.strip())
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    # Existing transport/arena/pack agreement remain separate and unchanged.
    regressions={}
    for name in ('ssa_net_check','ssa_net_admission_check','ssa_arena_session_check','ssa_multiplayer_content_check'):
        p=native/(name+'.exe');q=subprocess.run([str(p)],capture_output=True,text=True,timeout=120)
        (out/(name+'.log')).write_text(q.stdout+q.stderr);assert q.returncode==0,q.stdout+q.stderr;regressions[p]=q.stdout.strip()
    report=dict(result='pass',date='2026-12-07',status='entry17 partial; private co-op agreement only;17/18 delivered',network=r.stdout.strip(),native=results,observer_rule_cases=132,guards=660,player_counts=[2,4,16],banks=['ROM','complete110','sparse55'],friendly_fire=[False,True],regressions={p.name:v for p,v in regressions.items()},source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,session,*regressions)},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Snapshot admission only. No live session binding, simulation/input/checksum exchange, transitions, playable launch, discovery, partial rosters or asset transfer. Native descriptors are copied before local guard probes and teardown; UDP later admits those copies. Local sockets, synthetic monotonic clocks and relay faults only; no physical LAN/router/internet validation or authentication. Existing SFX bank content is bound by the full package identity. Caller must preserve the described fresh session unchanged while admitting it.')
    (ROOT/'analysis/coop-agreement-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip());print('\n'.join(results));print('PASS original transport, admission, arena and content regressions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
