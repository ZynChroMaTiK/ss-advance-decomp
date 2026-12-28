"""Actual SLADE scenery controls, folder/GRO publication and native admission."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source,sprite_editor
from catalog import definition
from png_profile import encode,decode
from sprite_fixtures import populate
from map_fixtures import text


def fixture(root):
    tool.init(root,'timeline');tool.new_map(root,'first');source,obj,sprite=populate(root,tool);m=tool.manifest(root)
    colors=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    pixels=bytes(20+(x//32)*2+y//32 if 4<=x%32<28 and 2<=y%32<32 else 0 for y in range(64) for x in range(256))
    tool.write_atomic(root/'images/prop.png',encode(256,64,pixels,colors,True))
    sprite.update(directions=8,frames=[dict(name=f'd{d}f{f}',rect=[d*32,f*32,32,32],pivot=[16,32]) for d in range(8) for f in range(2)])
    anim=definition('animation','timeline','prop');anim.update(sprite=sprite['id'],sequences={'idle':{'frames':[{'frame':'d0f0','ticks':3},{'frame':'d0f1','ticks':5}],'loop':True}})
    obj['animation']=anim['id'];source['thing'].append(dict(source['thing'][1],x=500,angle=180,user_ssa_id='second'))
    for kind,value in (('sprite',sprite),('object',obj),('animation',anim)):
        path=f'definitions/{kind}/prop.{kind}.json';tool.write_atomic(root/path,tool.dump(value));m['assets'][value['id']]=path
    tool.save_manifest(root,m)
    path=root/m['assets']['timeline:map/first'];value=tool.read_json(path);value.update(spatialProfile='sector-tree',gameplay={'title':'Timeline test'});tool.write_atomic(path,tool.dump(value))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))


def main():
    report={'result':'running','date':datetime.date.today().isoformat()}
    try:
        with tempfile.TemporaryDirectory(prefix='sprite-editor-',dir=ROOT/'build') as tmp:
            work=Path(tmp);folder=work/'source';fixture(folder);archive=work/'source.gro';tool.pack(folder,archive)
            before=sprite_editor.source_files(folder)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_SPRITE_TEST_PROJECT=str(folder),SSA_SPRITE_TEST_ARCHIVE=str(archive))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('sprite-editor-result.txt','integration-result.txt'):
                (results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=180)
            assert run.returncode==0,run.returncode
            for name in ('sprite-editor-result.txt','integration-result.txt'):
                result=(results/name).read_text();assert result.startswith('PASS'),result;report[name]=result.strip()
            report['native']=[]
            for index,source in enumerate((folder,archive)):
                if source.is_file():stage=work/'restored';tool.unpack(source,stage)
                else:stage=source
                after=sprite_editor.source_files(stage)
                for name in ('maps/first.udmf','images/prop.png','definitions/object/prop.object.json'):
                    assert after[name]==before[name],name
                sprite=tool.read_json(stage/'definitions/sprite/prop.sprite.json');image=decode(after[sprite['image']])
                assert (image['width'],image['height'])==(288,68) and sprite['worldSize']==[72,68]
                original=decode(before['images/prop.png']);assert image['palette']==original['palette']
                for d in range(8):
                    for f in range(2):
                        for y in range(32):
                            assert original['pixels'][(f*32+y)*256+d*32:(f*32+y)*256+d*32+32]==image['pixels'][(f*34+y)*288+d*36+4:(f*34+y)*288+d*36+36]
                compiled=work/f'map-{index}.zip';tool.write_zip(compiled,map_compiler.compile_map(stage,'timeline:map/first',tool))
                native=ROOT/'build/native-windows/Release/ssa_decorations_check.exe'
                checked=subprocess.run([str(native),str(ROOT/'orig/SSA.gba'),str(compiled)],capture_output=True,text=True,timeout=120)
                output=checked.stdout+checked.stderr;print(output);assert checked.returncode==0,output;report['native'].append(output.strip())
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
                          pixel_index_and_palette_preservation=True,original_atlas_and_map_and_collision_preserved=True,
                          stale_apply_rejected=True,folder_and_gro_reopen=True,installed_packs_changed=False,
                          previews=[str((results/f'sprite-preview-{i}.png').relative_to(ROOT)).replace('\\','/') for i in range(2)],
                          native_scope='eight directions, two padded frames, timed loop/finish, runtime tick/pause, Original and Software draws, shared resource ownership',
                          manual_editor_session=False)
    finally:(ROOT/'analysis/sprite-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
