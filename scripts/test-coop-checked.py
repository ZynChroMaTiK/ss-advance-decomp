"""Run live native checksum and PC scheduling verification over loopback UDP."""
from pathlib import Path
import hashlib,json,re,subprocess,sys,time
from contextlib import ExitStack

ROOT=Path(__file__).resolve().parents[1]
REPORT=ROOT/'analysis/coop-checked-validation.json'
SAN=ROOT/'analysis/coop-checked-transport-validation.json'
PRIOR=ROOT/'analysis/coop-digest-validation.json'
EXE=ROOT/'build/native-windows/Release/ssa_coop_checked_check.exe'
SOURCES=('CMakeLists.txt','include/ssa/coop_checked.h','src/coop_checked.c','src/coop_checked_frame.inc',
         'src/coop_checked_transition.inc','src/coop_transition_internal.h','tests/coop_checked_campaign.inc',
         'src/coop_agreement_internal.h','src/coop_agreement.c','src/coop_agreement_session.c',
         'src/coop_commands.c','src/coop_verify.c','src/coop_session.c','src/coop_digest.c',
         'src/coop_digest_session.inc','src/pc_input.c','src/net.c','tests/test_coop_checked.c',
         'tests/test_coop_selection.c','tests/net_test_relay.h','scripts/test-coop-checked.py')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def hashes(paths):return {p.relative_to(ROOT).as_posix():sha(p) for p in paths}
def validate(path):
    report=json.loads(path.read_text())
    assert report['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in report.get(key,{}).items():assert sha(ROOT/n)==h,f'Stale {path.name}: {n}'
    return report
def processes(folder,rom,package,count,ff,audio=False):
    peers=[]
    logs=[]
    with ExitStack() as files:
        deadline=time.monotonic()+150
        try:
            port=0
            for slot in range(count):
                path=folder/f'peer-{count}-{ff}-{slot}.log'
                logs.append(path)
                log=files.enter_context(path.open('wb'))
                args=[str(EXE),str(rom),str(package),str(slot),str(port),str(ff)]
                if audio:args.append('audio')
                peers.append(subprocess.Popen(args,
                    cwd=folder,stdout=log,stderr=subprocess.STDOUT))
                if not slot:
                    while not port:
                        text=path.read_text()
                        match=re.search(r'PORT (\d+)',text)
                        if match:port=int(match[1])
                        else:
                            assert peers[0].poll() is None and time.monotonic()<deadline,text
                            time.sleep(.02)
            while any(peer.poll() is None for peer in peers):
                assert time.monotonic()<deadline,f'Team {count}/{ff} timed out'
                for peer,path in zip(peers,logs):
                    assert peer.returncode in (None,0),path.read_text()
                time.sleep(.05)
            digests=set()
            complete=set()
            ticks=306 if count==2 else 9
            for slot,(peer,path) in enumerate(zip(peers,logs)):
                match=re.search(rf'FATAL {slot} {ticks} {3+ff} ([0-9a-f]{{64}})',path.read_text())
                assert peer.returncode==0 and match,path.read_text()
                digests.add(match[1])
                end=re.search(rf'COMPLETE {slot} 1 {6+ff} ([0-9a-f]{{64}})',path.read_text())
                assert end,path.read_text()
                complete.add(end[1])
            assert len(digests)==len(complete)==1,(digests,complete)
            return dict(players=count,friendly_fire=ff,tick=ticks,generation=3+ff,digest=digests.pop(),
                        completed_tick=1,completed_generation=6+ff,completed_digest=complete.pop())
        finally:
            for peer in peers:
                if peer.poll() is None:peer.kill()
                peer.wait()
def main():
    out=ROOT/'build/coop-checked'
    out.mkdir(exist_ok=True)
    inputs=[ROOT/'orig/SSA.gba',*(ROOT/f'build/coop-audio-device/output-{i}-{i}.zip' for i in range(3)),
            *(ROOT/f'build/coop-lifecycle/lifecycle-{n}.zip' for n in (2,4,16))]
    campaign=[ROOT/f'build/coop-advance/advance-{n}-{carry}-False.zip' for carry in (False,True) for n in (2,4,16)]
    campaign.append(ROOT/'build/coop-advance/advance-2-True-True.zip')
    sources=[ROOT/n for n in SOURCES]+sorted((ROOT/'include/ssa').glob('*.h'))
    before=hashes([*inputs,*campaign,*sources,EXE])
    teams=[processes(out,inputs[0],package,count,ff)
           for count,package in zip((2,4,16),inputs[4:]) for ff in (0,1)]
    print('PASS UDP respawn, wipe, veto, retry, advance and completion in 44 Windows processes across six teams',flush=True)
    flow=subprocess.run([str(EXE),str(inputs[0]),*map(str,campaign)],cwd=out,capture_output=True,text=True,timeout=600)
    (out/'campaign.log').write_text(flow.stdout+flow.stderr)
    assert flow.returncode==0 and '88 advances, 88 retries, 88 completions, 532 aborted votes, 4 failed loads' in flow.stdout,flow.stdout+flow.stderr
    print(flow.stdout.strip(),flush=True)
    result=subprocess.run([str(EXE),*map(str,inputs)],cwd=out,capture_output=True,text=True,timeout=600)
    (out/'native.log').write_text(result.stdout+result.stderr)
    assert result.returncode==0,result.stdout+result.stderr
    assert before==hashes([*inputs,*campaign,*sources,EXE])
    assert '24 teams, 3124 steps, 3212 matched boundaries, 88 divergence stops' in result.stdout
    assert '264 samples, 264 steps' in result.stdout
    assert '13420 steps, 88 blocked, 84 restored inventories' in result.stdout
    assert '44 stopped peers, 6 delayed guests' in result.stdout
    assert re.search(r'[1-9]\d* ahead, [1-9]\d* duplicates',result.stdout)
    verified=validate(SAN)
    report=dict(result='pass',date='2026-12-18',native=result.stdout.strip(),campaign=flow.stdout.strip(),sanitizer=verified['native'],processes=teams,
        source_sha256=hashes(sources),executable_sha256=hashes([EXE]),input_sha256=hashes(inputs+campaign),
        scope='Private v4 owned UDP checksums, PC event scheduler, requested respawn and staged campaign transitions. One-process fixtures use controlled delays, loss, duplication, cancellation, unsupported destinations, carry/reset, score divergence, direct native input reference, staged PC events, synthetic clock and draw failures. Separate Windows processes use real clocks and loopback with 2/4/16 players. Controlled void floors, placement, inventory and accelerated death timer for larger process teams and wipe fixtures. Sanitizers substitute native session and digest. No physical LAN, launcher, uninterrupted campaign or performance claim.')
    REPORT.write_text(json.dumps(report,indent=2)+'\n')
    print(result.stdout.strip())
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-digest.py'),'--audit-only'],check=True)
    current=validate(REPORT)
    assert validate(SAN)['native']==current['sanitizer']
    current['regression_evidence_sha256']=hashes([SAN,PRIOR])
    REPORT.write_text(json.dumps(current,indent=2)+'\n')
    print('PASS current v4 owner, scheduler, lifecycle, sanitizer and prior regression evidence')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
