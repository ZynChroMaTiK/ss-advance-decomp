"""Actual digest serializer on relocated value fixtures, with ASan/UBSan."""
from pathlib import Path
import hashlib,json,os,subprocess
ROOT=Path(__file__).resolve().parents[1]
SOURCES=('include/ssa/coop_digest.h','src/coop_digest_internal.h','src/coop_digest.c','src/room_preview.c','src/preview_digest.h','tests/test_coop_digest_values.c','tests/test_coop_digest_values.py')
out=ROOT/'build/coop-digest-values';out.mkdir(exist_ok=True)
flags=['-std=c11','-O1','-g','-Wall','-Wextra','-Werror','-pedantic','-fsanitize=address,undefined','-fno-sanitize-recover=all','-no-pie','-ffunction-sections','-fdata-sections','-Iinclude']
objects=[]
for source in ('tests/test_coop_digest_values.c','src/coop_digest.c','src/room_preview.c'):
    obj=out/(Path(source).stem+'.o');objects.append(obj)
    # Unchanged preview translation unit has pre-existing indentation warnings.
    extra=['-Wno-error=misleading-indentation'] if source=='src/room_preview.c' else []
    r=subprocess.run(['gcc',*flags,*extra,'-c',source,'-o',str(obj)],cwd=ROOT,capture_output=True,text=True)
    (out/(Path(source).stem+'.log')).write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
exe=out/'check'
subprocess.run(['gcc',*flags,*map(str,objects),'-Wl,--gc-sections','-lm','-o',str(exe)],cwd=ROOT,check=True)
r=subprocess.run([str(exe)],capture_output=True,text=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=1'),timeout=90)
assert r.returncode==0,r.stdout+r.stderr
sources=tuple(dict.fromkeys(SOURCES+tuple(str(p.relative_to(ROOT)) for p in sorted((ROOT/'include/ssa').glob('*.h')))))
(ROOT/'analysis/coop-digest-values-validation.json').write_text(json.dumps(dict(result='pass',date='2026-12-17',native=r.stdout.strip(),scope='Actual canonical value serializer and existing SHA256; relocated synthetic SsaNativeGame fields, not native simulation or networking. Changed digest/test code compiles with strict GCC; unchanged room_preview.c permits its existing misleading-indentation warnings. ASan/UBSan/leak detection enabled.',source_sha256={n:hashlib.sha256((ROOT/n).read_bytes()).hexdigest() for n in sources}),indent=2)+'\n')
print(r.stdout.strip())
