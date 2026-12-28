"""Private co-op owner-thread PCM output, fault model and muted Windows device."""
from pathlib import Path
import hashlib,json,os,re,runpy,subprocess,sys,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool
SOURCES=('include/ssa/coop_audio_device.h','src/coop_audio_device.c','platform/win32/coop_audio_win32.h','platform/win32/coop_audio_win32.c','tests/test_coop_audio_queue.c','tests/test_coop_audio_queue.py','tests/test_coop_audio_device.c','tests/test_coop_audio_win32_faults.c','scripts/test-coop-audio-device.py','CMakeLists.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-sound-replacements.py'),'--audit-only'],check=True)
    p=ROOT/'analysis/coop-audio-device-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale device gate: {n}'
    q=ROOT/'analysis/coop-audio-queue-validation.json';s=json.loads(q.read_text());assert s['result']=='pass'
    for n,h in s['source_sha256'].items():assert sha(ROOT/n)==h,f'Stale queue sanitizer: {n}'
    r['regression_evidence_sha256']={str(p.relative_to(ROOT)):sha(p) for p in (q,ROOT/'analysis/coop-sound-replacements-validation.json')}
    (ROOT/'analysis/coop-audio-device-validation.json').write_text(json.dumps(r,indent=2)+'\n')
    print('PASS current co-op device, queue sanitizer and prior delivery evidence')
def main():
    out=ROOT/'build/coop-audio-device';out.mkdir(exist_ok=True)
    originals=[ROOT/f'build/{folder}/{name}-{p}{tail}.zip' for folder,name,tail in [('coop-footsteps','footsteps','-True'),('coop-player-sounds','players',''),('coop-enemy-sounds','enemy-11',''),('coop-movers','movers','')] for p in (2,4,16)]
    banks=[ROOT/'build/coop-sound-replacements'/f'{n}.bin' for n in ('full','sparse')]
    inputs={p:sha(p) for p in originals+banks+[ROOT/'orig/SSA.gba']};packages=[]
    for variant,bank in enumerate([None,*banks]):
        for i,p in enumerate(originals):
            with zipfile.ZipFile(p) as z:entries={n:z.read(n) for n in z.namelist()}
            if bank:entries['original-sounds.bin']=bank.read_bytes()
            target=out/f'output-{variant}-{i}.zip';tool.write_zip(target,entries);packages.append(target)
    exe=ROOT/'build/native-windows/Release/ssa_coop_audio_device_check.exe';env=os.environ.copy();env.pop('SSA_TEST_ORIGINAL_SOUNDS',None)
    r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=out,capture_output=True,text=True,env=env,timeout=900)
    (out/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    m=re.search(r'(\d+) observer cases, (\d+) unchanged steps, (\d+) matched PCM frames, (\d+) guards, (\d+) muted real-device runs',r.stdout);assert m,r.stdout
    cases,steps,frames,guards,devices=map(int,m.groups());assert (cases,steps,guards,devices)==(264,25344,792,9) and frames>0
    fault_exe=exe.with_name('ssa_coop_audio_win32_faults_check.exe')
    fault=subprocess.run([str(fault_exe)],capture_output=True,text=True,timeout=30)
    (out/'faults.log').write_text(fault.stdout+fault.stderr);assert fault.returncode==0,fault.stdout+fault.stderr
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    report=dict(result='pass',date='2026-12-07',status='entry17 partial; private Windows PCM output; 17/18 delivered',native=r.stdout.strip(),winmm_faults=fault.stdout.strip(),observer_cases=cases,simulation_steps=steps,pcm_frames=frames,guards=guards,muted_real_device_runs=devices,sample_rates=[8000,44100,48000],player_counts=[2,4,16],banks=['ROM','complete110','sparse55'],renderers=['Original','Software','Vulkan'],source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in (exe,fault_exe)},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Private adapter only; no player-facing launch or network. Native controllers/PCM on controlled movement, health, enemy and exit/fatal-floor fixtures. Combined PCM compared to an independent session; not a native-SP oracle or uninterrupted campaign. Real waveOut runs have output gain0, not a listening test. Queue failures use detached session/sink doubles; WinMM API failures use the actual Windows adapter with substituted driver calls. No real hardware-failure injection. Gameplay music policy, native visual effects, launch scheduling, network and end-to-end validation remain.')
    (ROOT/'analysis/coop-audio-device-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(r.stdout.strip())
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
