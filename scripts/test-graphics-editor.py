"""Real original graphics grid -> source/GRO -> original native render consumers."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,base_graphics,runtime_mod
from sprite_editor import source_files
from test_graphics_editor import fixture
from png_profile import decode


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='graphics-editor-') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            rom=ROOT/'orig/SSA.gba';exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_GRAPHICS_EDITOR_PROJECT=str(folder),SSA_GRAPHICS_EDITOR_ARCHIVE=str(packed),SSA_GRAPHICS_EDITOR_ROM=str(rom))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('graphics-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=240)
            assert run.returncode==0,((results/'graphics-editor-result.txt').read_text() if (results/'graphics-editor-result.txt').exists() else run.returncode)
            for name in ('graphics-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[];expected=None
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before);assert {name for name in before if before[name]!=after[name]}=={'mod.json'}
                old=tool.parse_json(before['mod.json'].decode());new=tool.read_json(stage/'mod.json');assert {key for key in old if old[key]!=new[key]}=={'graphics'}
                assert new['graphics']['wall/egypt/000/0']=='images/edited-wall.png'
                # wxWidgets screenshot uses RGB; compare it to exact indexed-source RGB.
                from PIL import Image
                import io
                shown=Image.open(results/f'graphics-preview-{i}.png').convert('RGB');original=Image.open(io.BytesIO(before['images/edited-wall.png'])).convert('RGB');assert shown.size==original.size and shown.tobytes()==original.tobytes()
                entries=base_graphics.compile_overrides(stage,rom,tool)
                if expected is None:expected=entries
                else:assert expected==entries
                preview=work/f'graphics-{i}.zip';tool.write_zip(preview,runtime_mod.package(entries,'graphics','bindings','0.1.0','Bindings',tool))
                native=ROOT/'build/native-windows/Release/ssa_graphics_overrides_check.exe'
                checked=subprocess.run([str(native),str(rom),str(preview)],capture_output=True,text=True,timeout=90)
                output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          artwork_palettes_geometry_definitions_and_other_manifest_fields_preserved=True,preview_matches_indexed_source_rgb=True,
                          compiled_folder_and_gro_identical=True,installed_packs_changed=False,manual_editor_session=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/graphics-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
