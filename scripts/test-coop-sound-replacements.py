"""Owned co-op SFX bank admission and all existing PCM consumers with replacements."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib,json,os,runpy,struct,subprocess,sys,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import sound_compiler,ssa_tool as tool
base=runpy.run_path(str(ROOT/'scripts/test-coop-effect-sounds.py'))
SOURCES=tuple(dict.fromkeys(base['SOURCES']+('src/coop_preview.c','include/ssa/coop_preview.h','src/coop_music.inc','src/audio/sound_bank.c','include/ssa/sound_bank.h','src/audio.c','src/preview_digest.h','src/room_preview.c','tests/coop_audio_oracle.inc','tests/test_coop_music.c','tests/test_coop_sound_replacements.c','editors/slade-ssa/backend/coop_compiler.py','editors/slade-ssa/backend/sound_compiler.py','editors/slade-ssa/tests/test_coop_sound_replacements.py','scripts/test-coop-sound-replacements.py','CMakeLists.txt')))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def entries(p):
    with zipfile.ZipFile(p) as z:return {n:z.read(n) for n in z.namelist()}
def run(cmd,log,env=None,timeout=900):
    r=subprocess.run(list(map(str,cmd)),cwd=ROOT,capture_output=True,text=True,env=env,timeout=timeout)
    log.write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
    print(r.stdout.strip() or r.stderr.strip(),flush=True);return r.stdout.strip()
def audit():
    subprocess.run([sys.executable,str(ROOT/'scripts/test-coop-effect-sounds.py'),'--audit-only'],check=True)
    p=ROOT/'analysis/coop-sound-replacements-validation.json';r=json.loads(p.read_text());assert r['result']=='pass'
    for key in ('source_sha256','executable_sha256','input_sha256'):
        for n,h in r[key].items():assert sha(ROOT/n)==h,f'Stale replacement evidence: {n}'
    previous=ROOT/'analysis/coop-effect-sounds-validation.json'
    r['regression_evidence_sha256']={str(previous.relative_to(ROOT)):sha(previous)}
    p.write_text(json.dumps(r,indent=2)+'\n');print('PASS current replacement-bank and prior co-op evidence')
def main():
    out=ROOT/'build/coop-sound-replacements';out.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release'
    env=os.environ.copy();env.pop('SSA_TEST_ORIGINAL_SOUNDS',None)
    run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_coop_sound_replacements.py'],out/'unit.log',env)
    records={i:(b''.join(struct.pack('<h',((j*(i+7))%2048-1024)*8) for j in range(4096)),48000,4096,32768+i*256,0,128,32) for i in range(110)}
    banks={'full':sound_compiler.bank(records),'sparse':sound_compiler.bank({i:v for i,v in records.items() if not i%2})}
    for name,data in banks.items():(out/f'{name}.bin').write_bytes(data)
    legacy=ROOT/'build/coop-admission/coop-2.zip';original=entries(legacy);bad=[]
    def package(name,values):
        p=out/f'{name}.zip';tool.write_zip(p,values);return p
    def bank_package(name,data):return package(name,dict(original,**{'original-sounds.bin':bytes(data)}))
    good=bank_package('admission',banks['full']);changed=bytearray(banks['full']);changed[-1]^=1
    other=bank_package('changed',changed);sparse=bank_package('admission-sparse',banks['sparse'])
    for name,at,value in [('magic',0,0),('empty',8,0),('count',8,111),('reserved',12,1),('id',16,110),('duplicate',48,0),('offset',20,0),('bytes',24,0),('rate',28,12345),('frames',32,0),('gain',36,262145),('stereo',40,5),('loop',40,2),('centered',40,4),('flags',40,8),('priority',44,256),('voices',44,0)]:
        b=bytearray(banks['full']);struct.pack_into('<I',b,at,value if name!='voices' else 128);bad.append(bank_package('bad-'+name,b))
    for name,b in [('empty-bank',b''),('short',banks['full'][:-1]),('tail',banks['full']+b'x')]:bad.append(bank_package('bad-'+name,b))
    good_entries=entries(good)
    for name,e in [('unknown',dict(original,**{'unknown.bin':banks['full']})),('four',dict(good_entries,extra=b'x'))]:bad.append(package('bad-'+name,e))
    reordered=out/'bad-order.zip'
    with zipfile.ZipFile(good) as source,zipfile.ZipFile(reordered,'w') as target:
        for info in reversed(source.infolist()):target.writestr(info,source.read(info.filename))
    bad.append(reordered)
    for name,raw in [('crc',good.read_bytes()),('zip-tail',good.read_bytes()+b'x'),('zip-short',good.read_bytes()[:-1])]:
        if name=='crc':raw=bytearray(raw);raw[30+12]^=1
        p=out/f'bad-{name}.zip';p.write_bytes(raw);bad.append(p)
    exe=native/'ssa_coop_sound_replacements_check.exe'
    admission=run([exe,ROOT/'orig/SSA.gba',legacy,good,other,sparse,*bad],out/'admission.log',env)
    players=(2,4,16)
    groups={
        'sounds':[ROOT/f'build/coop-sounds/sounds-{p}-{c}-{m}.zip' for p,c,m in [(p,c,False) for c in (False,True) for p in players]+[(2,True,True)]],
        'footsteps':[ROOT/f'build/coop-footsteps/footsteps-{p}-{c}.zip' for c in (False,True) for p in players],
        'player-sounds':[ROOT/f'build/coop-player-sounds/players-{p}.zip' for p in players]+[ROOT/f'build/coop-{k}/{k}-{p}.zip' for k in ('lifecycle','switches') for p in players],
        'enemy-sounds':[ROOT/f'build/coop-enemy-sounds/enemy-{k}-{p}.zip' for k in range(5,17) if k not in (14,15) for p in players]+[ROOT/f'build/coop-boss/boss-{k}-{p}.zip' for k in (14,15) for p in players],
        'mover-sounds':[ROOT/f'build/coop-movers/movers-{p}.zip' for p in players]+[ROOT/f'build/coop-mover-sounds/capacity-{p}.zip' for p in players],
        'damage-sounds':[ROOT/f'build/coop-enemy-sounds/enemy-{k}-{p}.zip' for k in (11,8) for p in players]+[ROOT/f'build/coop-hazards/hazards-{p}.zip' for p in players],
        'effect-sounds':[ROOT/f'build/coop-player-sounds/players-{p}.zip' for p in players]+[ROOT/f'build/coop-enemy-sounds/enemy-{k}-{p}.zip' for k in (8,5,16) for p in players]+[ROOT/f'build/coop-lifecycle/lifecycle-{p}.zip' for p in players]
    }
    inputs={p:sha(p) for p in {legacy,ROOT/'orig/SSA.gba',*(p for group in groups.values() for p in group)}}
    suites=[];executables=[exe,native/'ssa_native_game.exe']
    for profile,bank in banks.items():
        env['SSA_TEST_ORIGINAL_SOUNDS']=str(out/f'{profile}.bin')
        for group,files in groups.items():
            packages=[]
            for i,p in enumerate(files):
                values=entries(p);assert list(values)==['campaign.zip','spawns.bin']
                packages.append(package(f'{profile}-{group}-{i}',dict(values,**{'original-sounds.bin':bank})))
            executable=native/f'ssa_coop_{group.replace("-","_")}_check.exe';executables.append(executable)
            suites.append((profile,group,[executable,ROOT/'orig/SSA.gba',*packages],env.copy()))
    # Build fixtures serially. Independent native processes only read the inputs.
    # Keep the bank environment and log private to each suite, and report in order.
    def check_suite(suite):
        profile,group,command,environment=suite
        output=run(command,out/f'{profile}-{group}.log',environment)
        if profile=='full' and group=='footsteps':
            wrong_env=environment.copy();del wrong_env['SSA_TEST_ORIGINAL_SOUNDS']
            mismatch=subprocess.run(list(map(str,command)),cwd=ROOT,capture_output=True,text=True,env=wrong_env,timeout=120)
            (out/'negative-control.log').write_text(mismatch.stdout+mismatch.stderr)
            assert mismatch.returncode!=0 and 'PCM mismatch' in mismatch.stderr,'Missing oracle bank must detect changed PCM'
        return dict(bank=profile,consumer=group,native=output)
    with ThreadPoolExecutor(max_workers=min(4,os.cpu_count() or 1)) as pool:
        results=list(pool.map(check_suite,suites))
    for p,h in inputs.items():assert sha(p)==h,f'Input changed: {p}'
    backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
    for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):
        assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends),str(dest)
    report=dict(result='pass',date='2026-12-03',status='entry17 partial; immutable original SFX banks; 17/18 delivered',admission=admission,malformed_inputs=len(bad),authoring_tests=3,pcm_gates=results,bank_sizes=[110,55],player_counts=[2,4,16],sample_rates=[8000,44100,48000],renderers=['Original','Software','Vulkan'],backend_files=len(backends),source_sha256={n:sha(ROOT/n) for n in SOURCES},executable_sha256={str(p.relative_to(ROOT)):sha(p) for p in set(executables)},input_sha256={str(p.relative_to(ROOT)):h for p,h in inputs.items()},limitations='Synthetic mono WAV banks and existing controlled placement, god-mode, fatal-floor, overflow and capacity fixtures. Original source cues and loop policy; all prior PCM/quiet comparisons retained. No listening test, combined device playback, uninterrupted campaign, visual-particle lifetime, gameplay music, networking or launch.')
    (ROOT/'analysis/coop-sound-replacements-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
