"""Real sky/map-entry controls -> folder/GRO -> native inventory and sky adoption."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,campaign_compiler,runtime_mod
from sprite_editor import source_files
from test_entry_editor import fixture


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='entry-editor-') as tmp:
            work=Path(tmp);folder=work/'source';identity=fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ENTRY_TEST_PROJECT=str(folder),SSA_ENTRY_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('entry-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            result=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=180)
            assert result.returncode==0,((results/'entry-editor-result.txt').read_text() if (results/'entry-editor-result.txt').exists() else result.returncode)
            for name in ('entry-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage);assert set(after)==set(before)
                changed={'definitions/sky/panorama.sky.json','definitions/map/first.map.json'}
                assert {name for name in before if before[name]!=after[name]}==changed
                rel='definitions/map/first.map.json';old=tool.parse_json(before[rel].decode());new=tool.read_json(stage/rel)
                assert {key for key in old if old[key]!=new[key]}=={'sky','gameplay','family','spatialProfile'}
                assert new['family']=='campaign:family/next' and new['spatialProfile']=='sector-tree'
                assert old['palette']==new['palette'] and old['sourceMap']==new['sourceMap']
                entries=campaign_compiler.compile_campaign(stage,identity,tool)
                preview=work/f'campaign-{i}.zip';package=work/f'campaign-{i}.ssamod';tool.write_zip(preview,entries)
                tool.write_zip(package,runtime_mod.package(entries,'campaign','campaign','0.1.0','Edited campaign',tool))
                native=ROOT/'build/native-windows/Release'
                for executable,payload in [('ssa_entry_editor_check.exe',package)]:
                    checked=subprocess.run([str(native/executable),str(ROOT/'orig/SSA.gba'),str(payload)],capture_output=True,text=True,timeout=90)
                    output=checked.stdout+checked.stderr;assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_artwork_geometry_events_and_unrelated_assets_preserved=True,map_family_and_explicit_convex_profile_verified=True,only_selected_sky_and_map_settings_rewritten=True,
                          installed_packs_changed=False,manual_editor_session=False,new_netricsa_support=False,
                          previews=[str((results/f'entry-preview-{i}.png').relative_to(ROOT)).replace('\\','/') for i in (1,3)])
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/map-binding-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
