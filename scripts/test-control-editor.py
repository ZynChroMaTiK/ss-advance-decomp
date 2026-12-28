"""Actual SLADE map-control grids -> folder/GRO -> original native controllers."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,control_editor as editor
from sprite_editor import source_files,digest
from test_control_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='control-editor-') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            original=map_compiler.compile_map(folder,'controls:map/first',tool)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_CONTROL_TEST_PROJECT=str(folder),SSA_CONTROL_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('control-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert run.returncode==0,((results/'control-editor-result.txt').read_text() if (results/'control-editor-result.txt').exists() else run.returncode)
            for name in ('control-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before);path='definitions/map/first.map.json'
                assert {name for name in before if before[name]!=after[name]}=={path}
                old=tool.parse_json(before[path].decode());new=tool.read_json(stage/path);assert {key for key in old if old[key]!=new[key]}=={'gameplay'}
                assert old['gameplay']['title']==new['gameplay']['title']
                entries=map_compiler.compile_map(stage,'controls:map/first',tool);assert entries['map.wod']==original['map.wod']
                for mode in ('door','lift'):
                    if mode=='lift':
                        state=dict(digest=digest(after),path=path,kind='controls',tables=editor.tables(new));state['tables']['movers'][0][2]='lift';state['tables']['movers'][0][4]='128'
                        _,entries,_=editor.plan(after,state,tool)
                    preview=work/f'map-{i}-{mode}.zip';tool.write_zip(preview,entries)
                    native=ROOT/'build/native-windows/Release/ssa_control_editor_check.exe'
                    checked=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),str(preview),mode],capture_output=True,text=True,timeout=90)
                    output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_geometry_placements_artwork_and_other_definitions_preserved=True,compiled_geometry_unchanged=True,
                          installed_packs_changed=False,manual_editor_session=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/control-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
