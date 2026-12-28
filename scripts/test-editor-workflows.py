"""Serial real-SLADE regression matrix plus a composed source-to-runtime workflow."""
from pathlib import Path
import argparse,datetime,hashlib,json,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1]
STAGES=['material','family','atlas','sprite','actor','control','encounter','audio','story','entry','exit','graphics','package','declaration','profile','composition']
REPORT=ROOT/'analysis/editor-workflow-validation.json'

def fingerprint():
    files=[ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe',*sorted((ROOT/'editors/slade-ssa/backend').glob('*.py')),*sorted((ROOT/'editors/slade-ssa/backend').glob('*.bin.z'))]
    h=hashlib.sha256()
    for p in files:h.update(p.relative_to(ROOT).as_posix().encode()+b'\0'+hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--only',nargs='+',choices=STAGES);args=parser.parse_args();identity=fingerprint()
    report={'result':'running','date':datetime.date.today().isoformat(),'build_fingerprint':identity,'stages':{},'roadmap_entry_7':'pending-verification'}
    if args.only and REPORT.exists():
        previous=json.loads(REPORT.read_text())
        if previous.get('build_fingerprint')==identity:report['stages']=previous['stages']
    def publish():REPORT.write_text(json.dumps(report,indent=2)+'\n')
    publish()
    for name in args.only or STAGES:
        script=ROOT/'scripts'/('test-editor-composition.py' if name=='composition' else f'test-{name}-editor.py')
        log=ROOT/'build'/f'editor-workflow-{name}.log';start=time.monotonic();print('START',name,flush=True)
        try:
            with log.open('w') as out:run=subprocess.run([sys.executable,str(script)],cwd=ROOT,stdout=out,stderr=subprocess.STDOUT,timeout=1500)
            if run.returncode:
                with log.open('a') as out:
                    for file in (f'{name}-editor-result.txt','integration-result.txt'):
                        detail=ROOT/'build/slade-ssa/bin/Release/ssa-selftest'/file
                        if detail.exists():out.write('\n'+file+'\n'+detail.read_text(errors='replace')[:65536])
                raise RuntimeError(f'exit {run.returncode}; see {log.name}')
            evidence=ROOT/'analysis'/('editor-composition-validation.json' if name=='composition' else f'{name}-editor-validation.json')
            detail=json.loads(evidence.read_text());assert detail['result']=='pass',detail
            assert fingerprint()==identity,'Build changed during the verification run'
            report['stages'][name]={'result':'pass','seconds':round(time.monotonic()-start,2),'script_sha256':hashlib.sha256(script.read_bytes()).hexdigest(),
                                    'log':str(log.relative_to(ROOT)),'evidence':detail}
            print('PASS',name,flush=True)
        except Exception as error:
            report['stages'][name]={'result':'fail','error':str(error),'log':str(log.relative_to(ROOT))};print('FAIL',name,str(error),flush=True)
        publish()
    complete=all(report['stages'].get(name,{}).get('result')=='pass' for name in STAGES)
    report.update(result='pass' if complete else 'incomplete',roadmap_entry_7='verification-passed' if complete else 'pending-verification',
                  installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    publish();return 0 if complete else 1
if __name__=='__main__':sys.exit(main())
