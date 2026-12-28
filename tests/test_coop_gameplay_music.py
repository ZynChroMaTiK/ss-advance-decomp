"""Linux ASan/UBSan replay of the Windows native co-op music fixtures."""
from pathlib import Path
import hashlib,json,os,shutil,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/coop-gameplay-music'
REPORT=ROOT/'analysis/coop-gameplay-music-validation.json'
RESULT=ROOT/'analysis/coop-gameplay-music-sanitizer-validation.json'
FLAGS='-O1 -g -include limits.h -Wno-error=misleading-indentation -Wno-error=pedantic -Wno-error=parentheses'
# Existing native rendering needs limits.h. runtime_mod.c needs the arena
# prototype and has an old partial initializer. Keep portability adjustments
# confined to this out-of-tree build. No sanitizer finding is suppressed.
LAUNCHER="""for source in "$@"; do
  if [[ $source == */src/runtime_mod.c ]]; then
    exec "$@" -include ssa/room_preview.h -Wno-error=missing-field-initializers
  fi
done
exec "$@"
"""
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    native=json.loads(REPORT.read_text())
    assert native['result']=='pass' and len(native['logs'])==33
    sources={**native['source_sha256']}
    for path in [Path(__file__).resolve(),ROOT/'CMakeLists.txt',ROOT/'third_party/libxmp/CMakeLists.txt']:
        sources[path.relative_to(ROOT).as_posix()]=sha(path)
    for key in (sources,native['input_sha256']):
        for n,h in key.items():assert sha(ROOT/n)==h,n
    cmake=shutil.which('cmake') or next((ROOT/'.venv-linux/lib').glob('python*/site-packages/cmake/data/bin/cmake'))
    with tempfile.TemporaryDirectory(prefix='ssa-gameplay-music-') as tmp:
        folder=Path(tmp);launcher=folder/'compile.sh';launcher.write_text(LAUNCHER)
        with (OUT/'asan-build.log').open('w') as log:
            subprocess.run([cmake,'-S',ROOT,'-B',folder,'-DSSA_SANITIZERS=ON','-DCMAKE_C_FLAGS='+FLAGS,
                '-DCMAKE_C_COMPILER_LAUNCHER=bash;'+str(launcher)],stdout=log,stderr=subprocess.STDOUT,check=True)
            subprocess.run([cmake,'--build',folder,'--target','ssa_coop_boss_check','-j3'],
                           stdout=log,stderr=subprocess.STDOUT,check=True)
        env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1')
        logs={}
        for label,expected in native['logs'].items():
            r=subprocess.run([folder/'ssa_coop_boss_check',ROOT/'orig/SSA.gba',OUT/(label+'.zip'),OUT/(label+'.expected')],
                             env=env,cwd=folder,capture_output=True,text=True,timeout=240)
            print(label,r.stdout.strip(),flush=True)
            assert r.returncode==0 and not r.stderr and r.stdout.strip()==expected,(label,r.returncode,r.stdout,r.stderr)
            logs[label]=r.stdout.strip()
    report=dict(result='pass',date='2026-12-19',logs=logs,source_sha256=sources,input_sha256=native['input_sha256'],
        compiler_flags=FLAGS,scope='Actual Linux native session, audio and package admission under ASan, UBSan and leak checking. '
        'Windows fixture outcomes and counts compared. Controlled gameplay only. No device, renderer or network sanitizer claim.')
    RESULT.write_text(json.dumps(report,indent=2)+'\n')
    print('PASS 33 native gameplay music sanitizer cases')
if __name__=='__main__':main()
