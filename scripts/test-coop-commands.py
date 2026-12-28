"""Private command codec/sequencer against direct native input batches."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_commands.h','src/coop_commands.c','include/ssa/coop_preview.h','include/ssa/coop_session.h','src/coop_motion.c','src/coop_session.c','tests/test_coop_commands.c','tests/test_coop_commands.py','tests/test_coop_commands_session.c','tests/test_coop_ranged.c','scripts/test-coop-commands.py','CMakeLists.txt')
SOURCES+=('src/coop_commands_internal.h',)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-connection.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-commands-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale command evidence: {n}'
    p=ROOT/'analysis/coop-commands-sanitizer-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale command sanitizer: {n}'
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-connection-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current command rounds, sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-commands';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    packages=[ROOT/f'build/coop-audio-device/output-{bank}-{players}.zip' for bank in range(3) for players in range(3)]
    inputs={p:sha(p) for p in packages+[ROOT/'orig/SSA.gba']};results={}
    for name,args in [('ssa_coop_commands_check',[]),('ssa_coop_commands_session_check',[ROOT/'orig/SSA.gba',*packages])]:
        exe=native/(name+'.exe');r=subprocess.run([str(exe),*map(str,args)],cwd=out,capture_output=True,text=True,timeout=900)
        (out/(name+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr;results[exe]=r.stdout.strip();print(r.stdout.strip(),flush=True)
    assert '1935 rounds, 17415 canonical batches, 30960 stable resend peeks, 391 rejected' in next(iter(results.values()))
    assert '264 observer cases, 25344 decoded/direct tick comparisons, 528 pause/rejection guards, 792 renderer draws' in list(results.values())[1]
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    report=dict(result='pass',date='2026-12-16',status='entry17 partial; private command rounds;17/18 delivered',results={p.name:v for p,v in results.items()},source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in results},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Command bytes handed off in memory, not through admission or UDP. Native observer sessions compare decoded input to direct input on twin worlds, using existing partial gameplay fingerprints, not a production cross-peer checksum or independent SP oracle. Empty-actor movement/event maps, two maps, both FF rules, ROM/full110/sparse55 banks; no claim of new combat coverage, synchronized lifecycle, playable launch or uninterrupted campaign. Sanitizer runs portable sequencing only.')
    (ROOT/'analysis/coop-commands-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
