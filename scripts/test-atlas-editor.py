"""Real atlas binding controls, owned canvas updates and native image/collision checks."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,sprite_editor
from sprite_editor import source_files
from test_atlas_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='atlas-editor-') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);packed=work/'source.gro';tool.pack(folder,packed)
            owned=work/'owned';fixture(owned);model=work/'model.zip';request=work/'state.bin'
            sprite_editor.inspect(owned,'definitions/object/prop.object.json',model,tool)
            with zipfile.ZipFile(model) as archive:request.write_bytes(archive.read('state.bin'))
            sprite_editor.apply(owned,request,tool)
            before={str(source):source_files(source) for source in (folder,packed,owned)}
            original=map_compiler.compile_map(folder,'props:map/first',tool);baseline=work/'baseline.zip';tool.write_zip(baseline,original)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ATLAS_TEST_PROJECT=str(folder),SSA_ATLAS_TEST_ARCHIVE=str(packed),SSA_ATLAS_TEST_OWNED=str(owned))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('atlas-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=300)
            assert run.returncode==0,((results/'atlas-editor-result.txt').read_text() if (results/'atlas-editor-result.txt').exists() else run.returncode)
            for name in ('atlas-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed,owned)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);old=before[str(source)];assert set(after)==set(old)
                changed={'definitions/sprite/prop.sprite.json'}
                if source==owned:
                    changed.add('images/scenery/prop.png');assert after['images/scenery/prop.png']==old['images/next.png']
                assert {n for n in old if old[n]!=after[n]}==changed
                sprite=tool.read_json(stage/'definitions/sprite/prop.sprite.json');previous=tool.parse_json(old['definitions/sprite/prop.sprite.json'].decode())
                for key in ('frames','directions','worldSize'):assert sprite[key]==previous[key]
                entries=map_compiler.compile_map(stage,'props:map/first',tool);assert entries['map.wod']==original['map.wod']
                preview=work/f'map-{i}.zip';tool.write_zip(preview,entries)
                run=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_atlas_editor_check.exe'),str(ROOT/'orig/SSA.gba'),str(baseline),str(preview)],capture_output=True,text=True,timeout=90)
                output=run.stdout+run.stderr;assert run.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_gro_and_owned_canvas=True,
                          source_artwork_geometry_placements_collision_and_other_definitions_preserved=True,compiled_geometry_unchanged=True,
                          installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/atlas-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
