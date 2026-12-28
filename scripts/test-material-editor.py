"""Real SLADE material controls -> GRO/folder -> native static wall/fence admission."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source,campaign_compiler,runtime_mod
from sprite_editor import source_files
from catalog import definition
from fence_fixtures import populate
from map_fixtures import text
from png_profile import encode,decode


def fixture(root):
    tool.init(root,'materials');tool.new_map(root,'first');source,fence=populate(root,tool);m=tool.manifest(root)
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    for name,color in (('wall',5),('next',7)):tool.write_atomic(root/f'images/{name}.png',encode(64,64,bytes([color])*4096,palette))
    obj=tool.read_json(root/'definitions/map/first.map.json');obj.update(gameplay={'title':'Material editor'},exits={'exit':'end'})
    tool.write_atomic(root/'definitions/map/first.map.json',tool.dump(obj));source['sector'][2]['user_ssa_exit']='exit'
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    campaign=definition('campaign','materials','main');campaign.update(title='Material editor',maps=[obj['id']],entryMap=obj['id'])
    rel='definitions/campaign/main.campaign.json';m['assets'][campaign['id']]=rel;tool.write_atomic(root/rel,tool.dump(campaign));tool.save_manifest(root,m)


def main():
    report={'result':'running','date':datetime.date.today().isoformat()}
    try:
        with tempfile.TemporaryDirectory(prefix='material-editor-') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);packed=work/'source.gro';tool.pack(folder,packed);before=source_files(folder)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_MATERIAL_TEST_PROJECT=str(folder),SSA_MATERIAL_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('material-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=180)
            assert run.returncode==0,run.returncode
            for name in ('material-editor-result.txt','integration-result.txt'):
                result=(results/name).read_text();assert result.startswith('PASS'),result;report[name]=result.strip()
            report['native']=[]
            for i,source in enumerate((folder,packed)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=source_files(stage)
                for name in before:
                    if name not in ('definitions/material/wall.material.json','resources/textures/SSAWALL.png'):assert before[name]==after[name],name
                resource=decode(after['resources/textures/SSAWALL.png']);assert resource['pixels'][64:68]==bytes([7])*4
                material=tool.read_json(stage/'definitions/material/wall.material.json');assert material['image']=='images/next.png' and not {'animation','layers'} & set(material)
                geometry=work/f'preview-{i}.zip';tool.write_zip(geometry,map_compiler.compile_map(stage,'materials:map/first',tool,campaign=True))
                entries=campaign_compiler.compile_campaign(stage,'materials:campaign/main',tool)
                package=work/f'campaign-{i}.bin';tool.write_zip(package,runtime_mod.package(entries,'campaign','materials','0.1.0','Material editor',tool))
                native=ROOT/'build/native-windows/Release/ssa_level_features_check.exe'
                checked=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),'fence',str(geometry),'campaign',str(package)],capture_output=True,text=True,timeout=120)
                output=checked.stdout+checked.stderr;print(output);assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),folder_and_gro_reopen=True,
                          source_images_geometry_and_other_definitions_preserved=True,generated_resource_refreshed=True,
                          native_admission=True,installed_packs_changed=False,manual_editor_session=False,
                          previews=[str((results/f'material-preview-{i}.png').relative_to(ROOT)).replace('\\','/') for i in range(2)])
    finally:(ROOT/'analysis/material-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
