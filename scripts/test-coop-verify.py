"""Windows digest agreement and chained current regression evidence."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_verify.h','src/coop_verify.c','include/ssa/player_limits.h','tests/test_coop_verify.c','tests/test_coop_verify.py','scripts/test-coop-verify.py','CMakeLists.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-live.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-verify-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale digest agreement evidence: {n}'
    p=ROOT/'analysis/coop-verify-sanitizer-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale digest agreement sanitizer: {n}'
    assert s['native']==r['native']
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-live-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current digest agreement, sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-verify';out.mkdir(exist_ok=True);exe=ROOT/'build/native-windows/Release/ssa_coop_verify_check.exe'
    r=subprocess.run([str(exe)],cwd=out,capture_output=True,text=True,timeout=90)
    (out/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    assert '752 rounds, 3289 settled peers' in r.stdout and '6690 malformed rejects, 3840 own-echo bit probes, 26 deadline/clock cases, 214 output/diagnostic guards' in r.stdout
    report=dict(result='pass',date='2026-12-17',status='remaining subtask1 partial;0/10 remaining subtasks complete;17/18 features delivered',native=r.stdout.strip(),source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(exe.relative_to(ROOT)):sha(exe)},limitations='Portable digest agreement only: caller-supplied opaque32-byte values, in-memory reliable-message handoff, synthetic clocks. No canonical native state projection/hash, actual admitted UDP exchange or live-owner execution gate. Existing v1/v2 transport, arena, package and gameplay remain unchanged. Mismatch slots are comparisons against host0, not blame or authentication. Success is staged queue/receipt agreement, not simultaneous gameplay. Subtask1 remains unchecked pending canonical native hashing, transport/owner integration and cross-observer/native divergence tests.')
    (ROOT/'analysis/coop-verify-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
