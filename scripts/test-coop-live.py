"""Owned native-session execution through admitted reliable UDP command rounds."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_connection.h','src/coop_connection.c','include/ssa/coop_relay.h','src/coop_relay.c','include/ssa/coop_session.h','src/coop_session.c','include/ssa/load_control.h','tests/test_coop_live.c','tests/test_coop_connection_owner.c','tests/test_coop_connection_owner.py','tests/test_coop_ranged.c','tests/net_test_relay.h','scripts/test-coop-live.py','CMakeLists.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-relay.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-live-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale live owner evidence: {n}'
    p=ROOT/'analysis/coop-connection-owner-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale owner sanitizer: {n}'
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-relay-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current owned live execution, owner sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-live';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    packages=[ROOT/f'build/coop-audio-device/output-{bank}-{players}.zip' for bank in range(3) for players in range(3)]
    inputs={p:sha(p) for p in packages+[ROOT/'orig/SSA.gba']};results={}
    for name,args in [('ssa_coop_connection_owner_check',[]),('ssa_coop_live_check',[ROOT/'orig/SSA.gba',*packages])]:
        exe=native/(name+'.exe');r=subprocess.run([str(exe),*map(str,args)],cwd=out,capture_output=True,text=True,timeout=900)
        (out/(name+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr;results[exe]=r.stdout.strip();print(r.stdout.strip(),flush=True)
    assert '48 legacy cases, 64 live cases, 312 rejected reentry probes, 18 native step calls, 104 released worlds, 68 released transports' in next(iter(results.values()))
    assert '36 teams, 264 observer worlds, 25344 owned/direct ticks, 1056 guards, 792 renderer draws, 348 cancelled opens, 3894 callback checks, 69 retained close failures, 18 local fatal stops, 18 departures' in list(results.values())[1]
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    report=dict(result='pass',date='2026-12-16',status='entry17 partial; private owned live execution;17/18 delivered',results={p.name:v for p,v in results.items()},source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in results},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Actual owner keeps native sessions and v2 UDP relay; explicit step executes one agreed batch. Same-observer direct-input references, partial existing gameplay fingerprints, empty-actor movement/event maps, bothFF,two maps,ROM/full110/sparse55 banks. Controlled void floors/positions force local team-wipe stops; pause/error/tick/query/finished edits probe local guards. Fatal close is local and peers deliberately stop before executing its batch; not synchronized death/retry. Package input copies erased/freed. Owner sanitizers use native/relay service doubles; no full-native ASan. No production cross-peer checksum, input sampler, lifecycle agreement, audio/frontend integration, physicalLAN/internet or uninterrupted campaign proof.')
    (ROOT/'analysis/coop-live-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
