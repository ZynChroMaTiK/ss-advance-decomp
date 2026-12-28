"""Real exit settings -> atomic source/GRO -> native campaign transitions."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,campaign_compiler,exit_editor as editor
from sprite_editor import source_files
from test_exit_editor import fixture,geometry


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='exit-editor-') as tmp:
            work=Path(tmp);folder=work/'source';identity=fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            original=map_compiler.compile_map(folder,'campaign:map/first',tool,campaign=True)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_EXIT_TEST_PROJECT=str(folder),SSA_EXIT_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('exit-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert run.returncode==0,((results/'exit-editor-result.txt').read_text() if (results/'exit-editor-result.txt').exists() else run.returncode)
            for name in ('exit-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            def native(stage,label,mode):
                preview=work/(label+'.zip');tool.write_zip(preview,campaign_compiler.compile_campaign(stage,identity,tool))
                check=ROOT/'build/native-windows/Release/ssa_exit_editor_check.exe'
                run=subprocess.run([str(check),str(ROOT/'orig/SSA.gba'),str(preview),mode],capture_output=True,text=True,timeout=90)
                output=run.stdout+run.stderr;assert run.returncode==0,output;report['native'].append(output.strip())
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before);path='definitions/map/first.map.json';assert {name for name in before if before[name]!=after[name]}=={path,'maps/first.udmf'}
                old=tool.parse_json(before[path].decode());new=tool.read_json(stage/path);assert {key for key in old if old[key]!=new[key]}=={'exits'}
                assert geometry(before['maps/first.udmf'])==geometry(after['maps/first.udmf'])
                assert map_compiler.compile_map(stage,'campaign:map/first',tool,campaign=True)==original
                native(stage,f'sector-{i}','sector')
            # The existing Ankh completion mode remains a bounded original pickup.
            path=folder/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']={'actors':[{'type':48,'x':640,'y':128}]};tool.write_atomic(path,tool.dump(obj))
            model=work/'ankh-model.zip';editor.inspect(folder,'definitions/map/first.map.json',model,tool)
            with zipfile.ZipFile(model) as archive:state=editor.unpack(archive.read('state.bin'))
            state['tables']['fields'][4][1]='ankh';request=work/'ankh-state.bin';request.write_bytes(editor.pack(state));editor.edit(folder,request,tool)
            native(folder,'ankh','ankh')
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          geometry_placements_artwork_other_definitions_and_gameplay_preserved_for_marker_edit=True,compiled_map_bytes_unchanged_for_marker_edit=True,
                          installed_packs_changed=False,manual_editor_session=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/exit-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
