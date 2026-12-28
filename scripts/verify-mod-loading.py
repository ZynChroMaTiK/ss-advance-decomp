"""Check source caches and real Win32 catalogue startup in fresh evidence.

Build ssa_mod_tools and ssa_mod_browser_win32_check first. Installed mods are
read-only inputs; the native test uses a private cache, profile and hidden window.
"""
import argparse,hashlib,json,os,subprocess,sys,time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--evidence-dir',required=True,type=Path)
    parser.add_argument('--mods',type=Path,default=ROOT/'mods')
    parser.add_argument('--native',type=Path,default=ROOT/'build/native-windows/Release')
    args=parser.parse_args();out=args.evidence_dir.resolve();out.mkdir(parents=True,exist_ok=False)
    mods=args.mods.resolve();native=args.native.resolve()
    def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
    protected=[ROOT/'orig/SSA.gba',*ROOT.glob('*.dat*'),*(p for p in mods.rglob('*') if p.is_file())]
    before={str(p):digest(p) for p in protected}
    (out/'preservation-before.json').write_text(json.dumps(before,indent=2)+'\n')
    report={'result':'running','runs':[]}
    def run(label,command,cwd,env=None,timeout=600):
        started=time.perf_counter()
        result=subprocess.run(command,cwd=cwd,env=env,capture_output=True,text=True,timeout=timeout)
        (out/(label+'.log')).write_text(result.stdout+result.stderr,encoding='utf-8')
        report['runs'].append({'name':label,'seconds':time.perf_counter()-started,'returncode':result.returncode})
        if result.returncode:raise RuntimeError(label+' failed; see '+str(out/(label+'.log')))
    try:
        suites=['test_loading_progress','test_asset_inventory','test_asset_cache','test_asset_stages','test_source_mod',
                'test_prepared_cache','test_mod_browser','test_unified_graphics']
        run('python-tests',[sys.executable,'-m','unittest','-v',*suites],ROOT/'editors/slade-ssa/tests')
        profile=out/'profile';profile.mkdir();save=profile/'save.dat';save.write_bytes(b'preserve profile sentinel')
        env=dict(os.environ,LOCALAPPDATA=str(profile/'local'),SSA_PYTHON=sys.executable)
        command=[str(native/'ssa_mod_browser_win32_check.exe'),str(ROOT/'orig/SSA.gba'),str(mods),str(save),'--catalogue-check']
        for label in ('cold','warm'):
            run('native-'+label,command,profile,env,315)
            if save.read_bytes()!=b'preserve profile sentinel':raise RuntimeError('private profile changed')
        if before!={str(p):digest(p) for p in protected}:raise RuntimeError('protected input changed')
        backend=ROOT/'editors/slade-ssa/backend'
        for path in backend.glob('*.py'):
            if path.read_bytes()!=(native/'mod-tools'/path.name).read_bytes():raise RuntimeError('stale deployed tool: '+path.name)
        report.update(result='pass',preserved=len(before),main_executable=digest(native/'ssa_native_game.exe'))
    except Exception as error:
        report.update(result='fail',error=str(error))
        raise
    finally:
        (out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
