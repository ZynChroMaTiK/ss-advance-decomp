"""Real scenery/enemy/pickup controls, atomic source saves and native behavior."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler
from sprite_editor import source_files
from test_actor_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='actor-editor-') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            original=map_compiler.compile_map(folder,'props:map/first',tool);baseline=work/'before.zip';tool.write_zip(baseline,original)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ACTOR_TEST_PROJECT=str(folder),SSA_ACTOR_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('actor-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert run.returncode==0,((results/'actor-editor-result.txt').read_text() if (results/'actor-editor-result.txt').exists() else run.returncode)
            for name in ('actor-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before)
                changed={f'definitions/{kind}/{name}.{kind}.json' for kind,name in [('object','prop'),('enemy','guard'),('pickup','supply')]}
                assert {name for name in before if before[name]!=after[name]}==changed
                entries=map_compiler.compile_map(stage,'props:map/first',tool);assert entries['map.wod']==original['map.wod']
                preview=work/f'map-{i}.zip';tool.write_zip(preview,entries)
                native=ROOT/'build/native-windows/Release/ssa_actor_editor_check.exe'
                checked=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),str(baseline),str(preview)],capture_output=True,text=True,timeout=90)
                output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_artwork_geometry_placements_and_unrelated_assets_preserved=True,compiled_geometry_unchanged=True,
                          installed_packs_changed=False,manual_editor_session=False,
                          previews=[str((results/f'actor-preview-{i}.png').relative_to(ROOT)).replace('\\','/') for i in (0,3)])
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/actor-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
