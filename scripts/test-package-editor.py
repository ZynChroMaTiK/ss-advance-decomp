"""Real package controls, preserved compiled content and native metadata admission."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,campaign_compiler,runtime_mod
from sprite_editor import source_files
from campaign_fixtures import campaign
from catalog import SUPPORTED_DEFINITIONS


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='package-editor-') as tmp:
            work=Path(tmp);folder=work/'source';identity=campaign(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            original=campaign_compiler.compile_campaign(folder,identity,tool);old=work/'old.ssamod';m=tool.manifest(folder)
            tool.write_zip(old,runtime_mod.package(original,'campaign',m['id'],m['release'],m['title'],tool))
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_PACKAGE_TEST_PROJECT=str(folder),SSA_PACKAGE_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('package-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            result=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert result.returncode==0,((results/'package-editor-result.txt').read_text() if (results/'package-editor-result.txt').exists() else result.returncode)
            for name in ('package-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            # The UI calls this packaged command; legacy catalog remains independently available.
            run=subprocess.run([sys.executable,str(exe.parent/'ssa/ssa_tool.py'),'supported-catalog'],capture_output=True,text=True)
            assert run.returncode==0 and run.stdout.splitlines()==list(SUPPORTED_DEFINITIONS),(run.stdout,run.stderr)
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before)
                assert {name for name in before if before[name]!=after[name]}=={'mod.json'}
                m=tool.manifest(stage);assert m==dict(tool.parse_json(before['mod.json'].decode()),title='Edited package',release='2.3.4')
                compiled=campaign_compiler.compile_campaign(stage,identity,tool);assert compiled==original
                package=work/f'edited-{i}.ssamod';tool.write_zip(package,runtime_mod.package(compiled,'campaign',m['id'],m['release'],m['title'],tool))
                run=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_package_editor_check.exe'),str(ROOT/'orig/SSA.gba'),str(old),str(package)],capture_output=True,text=True,timeout=90)
                output=run.stdout+run.stderr;assert run.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          all_compiled_campaign_bytes_unchanged=True,only_manifest_title_and_release_changed=True,
                          supported_creation_types=list(SUPPORTED_DEFINITIONS),existing_drafts_preserved=True,
                          installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/package-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
