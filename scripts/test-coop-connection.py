"""Owned live native worlds across private co-op UDP admission."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_connection.h','src/coop_connection.c','tests/test_coop_connection.c','tests/test_coop_connection_owner.c','tests/test_coop_connection_owner.py','scripts/test-coop-connection.py','include/ssa/coop_agreement.h','src/coop_agreement.c','src/coop_agreement_session.c','include/ssa/coop_session.h','src/coop_session.c','include/ssa/load_control.h','tests/net_test_relay.h','tests/test_coop_ranged.c','CMakeLists.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-agreement.py'),'--audit-only'],check=True)
    path=ROOT/'analysis/coop-connection-validation.json';r=json.loads(path.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale connection evidence: {n}'
    p=ROOT/'analysis/coop-connection-owner-validation.json';s=json.loads(p.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale owner sanitizer: {n}'
    r['regression_evidence_sha256']={str(q.relative_to(ROOT)):sha(q) for q in (p,ROOT/'analysis/coop-agreement-validation.json')}
    path.write_text(json.dumps(r,indent=2)+'\n');print('PASS current live connection, owner sanitizer and prior regression evidence')
def main():
    out=ROOT/'build/coop-connection';out.mkdir(exist_ok=True)
    packages=[ROOT/f'build/coop-audio-device/output-{bank}-{players}.zip' for bank in range(3) for players in range(3)]
    inputs={p:sha(p) for p in packages+[ROOT/'orig/SSA.gba']};exe=ROOT/'build/native-windows/Release/ssa_coop_connection_check.exe'
    r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=out,capture_output=True,text=True,timeout=900)
    (out/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    m=re.search(r'(\d+) teams, (\d+) owned observer worlds, (\d+) local guards, (\d+) cancelled opens, (\d+) callback checks, (\d+) renderer draws, (\d+) retained close failures, (\d+) mismatches, (\d+) rejected opens',r.stdout);assert m,r.stdout
    teams,worlds,guards,cancels,callbacks,draws,closes,mismatches,rejected=map(int,m.groups())
    assert (teams,worlds,guards,cancels,callbacks,draws,closes,mismatches,rejected)==(36,264,264,348,3894,792,51,7,36)
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    report=dict(result='pass',date='2026-12-16',status='entry17 partial; owned live world admission only;17/18 delivered',native=r.stdout.strip(),teams=teams,owned_worlds=worlds,local_guards=guards,cancelled_opens=cancels,callback_checks=callbacks,renderer_draws=draws,retained_close_failures=closes,mismatches=mismatches,player_counts=[2,4,16],banks=['ROM','complete110','sparse55'],maps=[0,1],friendly_fire=[False,True],renderers=['Original','Software','Vulkan'],source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(exe.relative_to(ROOT)):sha(exe)},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Private connection owns actual native worlds and transport during loopback admission. No simulation ticks, commands, checksums, transitions or playable frontend. ROM remains borrowed and immutable; package inputs are deliberately overwritten/freed after open. Local drift/close failures use controlled counter, pause, error, finished and query-active edits. Fingerprints cover existing gameplay test fields, not arbitrary memory; presentation drawing is allowed. Cancellation and failure retain older or failed worlds for inspection. Owner sanitizer uses service doubles. No physical LAN/router/internet or uninterrupted campaign validation.')
    report['rejected_opens']=rejected
    (ROOT/'analysis/coop-connection-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
