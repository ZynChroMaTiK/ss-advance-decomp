"""Native declaration grids through source archive export and linked campaign admission."""
from pathlib import Path
import datetime,hashlib,io,json,os,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,package_resolver as resolver,campaign_compiler
from sprite_editor import source_files
from link_fixtures import linked


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_7':'partial'}
    try:
        with tempfile.TemporaryDirectory(prefix='declaration-editor-') as tmp:
            work=Path(tmp);profile=linked(work);folder=work/'patch';path=folder/'mod.json';m=tool.read_json(path)
            m.update(dependencies=[],requiredCapabilities=[],overrides={});path.write_bytes(tool.dump(m));before=source_files(folder)
            packed=work/'patch.gro';tool.pack(folder,packed);base=campaign_compiler.compile_campaign(work/'campaign','campaign:campaign/main',tool)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_DECLARATION_TEST_PROJECT=str(folder),SSA_DECLARATION_TEST_ARCHIVE=str(packed))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('declaration-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=600)
            assert run.returncode==0,((results/'declaration-editor-result.txt').read_text() if (results/'declaration-editor-result.txt').exists() else run.returncode)
            for name in ('declaration-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[];compiled=[]
            for i,source in enumerate((folder,packed)):
                after=source_files(source);assert set(after)==set(before);assert {n for n in before if before[n]!=after[n]}=={'mod.json'}
                obj=tool.parse_json(after['mod.json'].decode());assert obj==dict(m,dependencies=[{'id':'campaign','release':'0.1.0'}],requiredCapabilities=['indexed-world-v1'],overrides={'campaign:material/wall':'patch:material/wall'})
                if i==0:
                    exported=work/'exported.gro'
                    run=subprocess.run([sys.executable,str(exe.parent/'ssa/ssa_tool.py'),'pack',str(folder),'--output',str(exported)],capture_output=True,text=True,timeout=120)
                    assert run.returncode==0,run.stdout+run.stderr
                    restored=work/'restored';tool.unpack(exported,restored);assert source_files(restored)==after
                p=tool.read_json(profile);p['packages']=[str(source),'campaign'];profile.write_bytes(tool.dump(p))
                target=work/f'linked-{i}.zip';entries,lock,_=resolver.build(profile,tool);tool.write_zip(target,entries);compiled.append(entries)
                assert lock['order']==['campaign','patch'] and lock['overrides']=={'campaign:material/wall':'patch:material/wall'}
                for name in ('maps/000.zip','maps/001.zip'):
                    with zipfile.ZipFile(io.BytesIO(entries[name])) as linked_map,zipfile.ZipFile(io.BytesIO(base[name])) as original:
                        assert linked_map.read('map.wod')==original.read('map.wod');assert linked_map.read('scene.bin')[-4096:]==bytes([7])*4096
                run=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_campaign_preview_check.exe'),str(ROOT/'orig/SSA.gba'),str(target)],capture_output=True,text=True,timeout=90)
                output=run.stdout+run.stderr;assert run.returncode==0,output;report['native'].append(output.strip())
            assert compiled[0]==compiled[1]
            backend=ROOT/'editors/slade-ssa/backend';files=[*backend.glob('*.py'),*backend.glob('*.bin.z')]
            for location in (exe.parent/'ssa',ROOT/'build/native-windows/Release/mod-tools'):assert all((location/p.name).read_bytes()==p.read_bytes() for p in files)
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),backend_files=len(files),
                          folder_gro_controls_and_reopen=True,dependency_folder_export_unpack=True,only_manifest_declarations_changed=True,
                          folder_gro_linked_equivalence=True,compiled_geometry_unchanged=True,exact_selected_wall_indices=True,
                          installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/declaration-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
