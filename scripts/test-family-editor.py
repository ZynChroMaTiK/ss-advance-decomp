"""Real family controls, owned-resource refresh and native map/campaign consumers."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source,campaign_compiler,runtime_mod
from sprite_editor import source_files
from png_profile import decode
from test_family_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='family-editor-') as tmp:
            work=Path(tmp);folder=work/'source';palette=fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            original=map_compiler.compile_map(folder,'families:map/first',tool)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_FAMILY_TEST_PROJECT=str(folder),SSA_FAMILY_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('family-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            result=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=180)
            assert result.returncode==0,((results/'family-editor-result.txt').read_text() if (results/'family-editor-result.txt').exists() else result.returncode)
            for name in ('family-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(before)-set(after)=={'resources/textures/OLD.png'};assert set(after)-set(before)=={'resources/textures/NEW.png'}
                for name in before:
                    if name not in ('definitions/family/main.family.json','resources/textures/OLD.png','resources/textures/SSAWALL.png'):assert before[name]==after[name],name
                image=decode(after['resources/textures/SSAWALL.png'],palette);assert image['pixels'][:4]==bytes([7,9,7,11])
                assert after['resources/textures/NEW.png']==after['resources/textures/SSAWALL.png']
                entries=map_compiler.compile_map(stage,'families:map/first',tool);assert entries['map.wod']==original['map.wod'];assert entries['scene.bin']!=original['scene.bin']
                expected=bytes(image['pixels'][y*64+x] for x in range(64) for y in range(64));assert entries['scene.bin'][580:580+4096]==expected
                preview=work/f'preview-{i}.zip';tool.write_zip(preview,entries)
                native=ROOT/'build/native-windows/Release'
                checked=subprocess.run([str(native/'ssa_map_preview_check.exe'),str(ROOT/'orig/SSA.gba'),str(preview),'corridor'],capture_output=True,text=True,timeout=90)
                output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
                # Build an isolated campaign from the edited source after checking
                # editor source preservation above. Never mutate installed packs.
                tool.add(stage,'campaign','main');cp=stage/'definitions/campaign/main.campaign.json';campaign=tool.read_json(cp)
                campaign.update(title='Family editor',maps=['families:map/first'],entryMap='families:map/first');tool.write_atomic(cp,tool.dump(campaign))
                mp=stage/'definitions/map/first.map.json';obj=tool.read_json(mp);obj['exits']={'leave':'end'};tool.write_atomic(mp,tool.dump(obj))
                source_map=map_source.parse(map_source.read_source((stage/'maps/first.udmf').read_bytes()));source_map['sector'][2]['user_ssa_exit']='leave'
                from map_fixtures import text as source_text
                blocks={key:source_map[key] for key in ('vertex','sector','sidedef','linedef','thing')}
                tool.write_atomic(stage/'maps/first.udmf',map_source.encode_source(source_text(blocks)))
                campaign_entries=campaign_compiler.compile_campaign(stage,campaign['id'],tool)
                package=work/f'campaign-{i}.ssamod';other=work/f'other-{i}.ssamod'
                tool.write_zip(package,runtime_mod.package(campaign_entries,'campaign','families','0.1.0','Family editor',tool))
                tool.write_zip(other,runtime_mod.package(campaign_entries,'campaign','families','0.1.1','Family editor',tool))
                checked=subprocess.run([str(native/'ssa_runtime_mod_check.exe'),str(ROOT/'orig/SSA.gba'),str(package),str(package),str(other)],capture_output=True,text=True,timeout=90)
                output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_artwork_geometry_palette_gameplay_and_unrelated_resources_preserved=True,
                          compiled_geometry_unchanged=True,compiled_texels_match_preview=True,installed_packs_changed=False,manual_editor_session=False,
                          previews=[str((results/f'family-preview-{i}.png').relative_to(ROOT)).replace('\\','/') for i in range(2)])
    except Exception as error:
        report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/family-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
