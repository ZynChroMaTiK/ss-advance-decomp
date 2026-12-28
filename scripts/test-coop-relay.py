"""Admitted UDP command relay with caller-owned native observer worlds."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_relay.h','src/coop_relay.c','src/coop_agreement.c','src/coop_agreement_internal.h','src/coop_agreement_session.c','include/ssa/coop_agreement.h','src/coop_commands.c','src/coop_commands_internal.h','include/ssa/coop_commands.h','src/net.c','include/ssa/net.h','include/ssa/coop_session.h','src/coop_session.c','tests/test_coop_relay.c','tests/test_coop_relay.py','tests/test_coop_relay_session.c','tests/net_test_relay.h','tests/test_coop_agreement.c','tests/test_coop_ranged.c','scripts/test-coop-relay.py','CMakeLists.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-commands.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-relay-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale relay evidence: {n}'
    p=ROOT/'analysis/coop-relay-sanitizer-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale relay sanitizer: {n}'
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-commands-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current UDP relay, sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-relay';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    packages=[ROOT/f'build/coop-audio-device/output-{bank}-{players}.zip' for bank in range(3) for players in range(3)]
    inputs={p:sha(p) for p in packages+[ROOT/'orig/SSA.gba']};results={}
    for name,args in [('ssa_coop_relay_check',[]),('ssa_coop_relay_session_check',[ROOT/'orig/SSA.gba',*packages])]:
        exe=native/(name+'.exe');r=subprocess.run([str(exe),*map(str,args)],cwd=out,capture_output=True,text=True,timeout=900)
        (out/(name+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr;results[exe]=r.stdout.strip();print(r.stdout.strip(),flush=True)
    assert '559 cases, 2816 canonical UDP batches' in next(iter(results.values()))
    native_result=list(results.values())[1]
    assert '36 teams, 264 observer worlds, 25344 relayed/direct tick comparisons, 528 pause/rejection guards, 792 renderer draws' in native_result
    m=re.search(r'(\d+) guest-ahead observations',native_result);assert m and int(m[1])>0
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    report=dict(result='pass',date='2026-12-16',status='entry17 partial; admitted UDP relay;17/18 delivered',results={p.name:v for p,v in results.items()},source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in results},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Private relay owns transport and rounds only; native worlds remain caller-owned. Gate keeps all team worlds and same-observer direct-input references alive through actual loopback UDP admission/exchange; empty-actor movement/event maps, two maps, both FF settings, ROM/full110/sparse55 banks. Synthetic monotonic clocks, controlled pause and host-delay fixtures, dropped DATA/ACK and duplicated reliable packets. Existing partial gameplay fingerprints are test comparisons, not a production cross-peer checksum or independent SP oracle. No automatic live-owner stepping, local input sampler, lifecycle agreement, playable frontend, physical LAN/router/internet or uninterrupted campaign proof. Sanitizers cover portable transport/relay/commands, not full native engine.')
    (ROOT/'analysis/coop-relay-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
