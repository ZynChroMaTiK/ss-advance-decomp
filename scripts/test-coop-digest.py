"""Native value digests across observers, presentation and lifecycle boundaries."""
from pathlib import Path
import hashlib,json,os,re,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_digest.h','src/coop_digest.c','src/coop_digest_internal.h','src/coop_digest_session.inc','src/coop_session.c','src/coop_respawn.inc','src/coop_internal.h','src/room_preview.c','src/preview_digest.h','src/coop_verify.c','tests/test_coop_digest.c','tests/test_coop_digest_values.c','tests/test_coop_digest_values.py','tests/test_coop_selection.c','scripts/test-coop-digest.py','CMakeLists.txt')

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-verify.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-digest-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale native digest evidence: {n}'
    p=ROOT/'analysis/coop-digest-values-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale digest sanitizer: {n}'
    assert s['native']==r['values']
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-verify-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current native digest, cross-platform value sanitizer and prior regression evidence')

def main():
    out=ROOT/'build/coop-digest';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    groups={
        'players':[ROOT/f'build/coop-player-sounds/players-{n}.zip' for n in (2,4,16)],
        'enemies':[ROOT/f'build/coop-enemy-sounds/enemy-{kind}-{n}.zip' for kind in (5,6,7,8,9,10,11,12,13,16) for n in (2,4,16)],
        'bosses':[ROOT/f'build/coop-boss/boss-{kind}-{n}.zip' for kind in (14,15) for n in (2,4,16)],
        'movers':[ROOT/f'build/coop-mover-sounds/capacity-{n}.zip' for n in (2,4,16)],
        'banks':[ROOT/f'build/coop-audio-device/output-{bank}-{n}.zip' for bank in range(3) for n in range(3)],
        'lifecycle':[ROOT/f'build/coop-lifecycle/lifecycle-{n}.zip' for n in (2,4,16)]}
    inputs={p:sha(p) for paths in groups.values() for p in paths};inputs[ROOT/'orig/SSA.gba']=sha(ROOT/'orig/SSA.gba')
    exe=native/'ssa_coop_digest_check.exe';value_exe=native/'ssa_coop_digest_values_check.exe';results={};totals=[0]*8
    for name,paths in groups.items():
        env=dict(os.environ);env.pop('SSA_DIGEST_LIFECYCLE',None)
        if name=='lifecycle':env['SSA_DIGEST_LIFECYCLE']='1'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,paths)],cwd=out,env=env,capture_output=True,text=True,timeout=900)
        (out/(name+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        m=re.search(r'PASS native digests: (\d+) observer cases, (\d+) digests, (\d+) renderer draws, (\d+) mutations, (\d+) atomic guards, (\d+) PCM frames, (\d+) agreement rounds, (\d+) lifecycle cases',r.stdout);assert m,r.stdout
        totals=[a+int(b) for a,b in zip(totals,m.groups())];results[name]=r.stdout.strip();print(name+': '+r.stdout.strip(),flush=True)
    r=subprocess.run([str(value_exe)],cwd=out,capture_output=True,text=True,timeout=90);assert r.returncode==0,r.stdout+r.stderr
    (out/'values.log').write_text(r.stdout+r.stderr)
    sanitizer=json.loads((ROOT/'analysis/coop-digest-values-validation.json').read_text());assert sanitizer['result']=='pass' and sanitizer['native']==r.stdout.strip()
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    sources=tuple(dict.fromkeys(SOURCES+tuple(str(p.relative_to(ROOT)) for p in sorted((ROOT/'include/ssa').glob('*.h')))+tuple(str(p.relative_to(ROOT)) for p in sorted((ROOT/'src').glob('coop_*.c')))))
    report=dict(result='pass',date='2026-12-17',status='remaining subtask1 partial;0/10 remaining subtasks complete;17/18 features delivered',results=results,totals=dict(zip(('observer_cases','digests','renderer_draws','mutations','atomic_guards','pcm_frames','in_memory_agreement_rounds','lifecycle_cases'),totals)),values=r.stdout.strip(),source_sha256={n:sha(ROOT/n) for n in sources},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,value_exe)},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Actual private native digest projection; stationary controlled commands with yaw and all ten weapon selections, god mode and replenished initial ammunition. Two maps per package, 2/4/16 players, every observer and both FF policies; content includes all original enemy controllers and bounded bosses, not a proof of every combat phase. Nonzero observers attach all seven audio consumers and render64 PCM frames/tick at three rates; observer0 remains quiet. Three renderers and presentation-field edits leave digests unchanged. Controlled void-floor deaths, placement and ammo edits cover requested respawn, wipe, cancelled/successful retry/advance and terminal completion. Actual native digests enter portable in-memory match/divergence rounds with deliberately altered gameplay fields; no admitted UDP/live-owner checksum gate. ASan/UBSan uses relocated synthetic value fixtures and the actual serializer/SHA256, not full native simulation. Immutable admitted package/ROM/definitions and valid runtime bindings are assumed; not arbitrary-memory validation, authentication, complete behavior proof or uninterrupted campaign acceptance.')
    (ROOT/'analysis/coop-digest-validation.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS native digest totals: '+json.dumps(report['totals']))

if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
