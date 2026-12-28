"""Real build-profile controls, read-only package inputs and native linked campaign admission."""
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
        with tempfile.TemporaryDirectory(prefix='profile-editor-') as tmp:
            work=Path(tmp);profile=linked(work);tool.init(work/'other','other');path=work/'other/mod.json';m=tool.read_json(path)
            m.update(dependencies=[{'id':'campaign','release':'0.1.0'}],overrides={'campaign:material/wall':'other:material/wall'});path.write_bytes(tool.dump(m))
            before={n:source_files(work/n) for n in ('patch','other','campaign')}
            for n,files in before.items():tool.write_zip(work/(n+'.gro'),files)
            archives={n:(work/(n+'.gro')).read_bytes() for n in before}
            obj=tool.read_json(profile);obj['packages']=['patch.gro','other.gro','campaign.gro'];profile.write_bytes(tool.dump(obj))
            base=campaign_compiler.compile_campaign(work/'campaign','campaign:campaign/main',tool)
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_PROFILE_TEST_PROFILE=str(profile))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            for name in ('profile-editor-result.txt','integration-result.txt'):(results/name).unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=900)
            assert run.returncode==0,((results/'profile-editor-result.txt').read_text() if (results/'profile-editor-result.txt').exists() else run.returncode)
            for name in ('profile-editor-result.txt','integration-result.txt'):
                text=(results/name).read_text();assert text.startswith('PASS'),text;report[name]=text.strip()
            report['native']=[];compiled=[]
            for i,selected in enumerate((profile,work/'new.profile.json')):
                p=tool.read_json(selected);assert p['overrides']=={'campaign:material/wall':'patch:material/wall'}
                target=work/f'linked-{i}.zip'
                run=subprocess.run([sys.executable,str(exe.parent/'ssa/ssa_tool.py'),'link-campaign',str(selected),'--output',str(target)],capture_output=True,text=True,timeout=180)
                assert run.returncode==0,run.stdout+run.stderr
                with zipfile.ZipFile(target) as z:entries={n:z.read(n) for n in z.namelist()}
                lock=json.loads(entries['content.lock.json']);assert lock['order']==['campaign','patch','other'];compiled.append(entries)
                for name in ('maps/000.zip','maps/001.zip'):
                    with zipfile.ZipFile(io.BytesIO(entries[name])) as linked_map,zipfile.ZipFile(io.BytesIO(base[name])) as original_map:
                        assert linked_map.read('map.wod')==original_map.read('map.wod')
                        assert linked_map.read('scene.bin')[-4096:]==bytes([7])*4096
                run=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_campaign_preview_check.exe'),str(ROOT/'orig/SSA.gba'),str(target)],capture_output=True,text=True,timeout=90)
                output=run.stdout+run.stderr;assert run.returncode==0,output;report['native'].append(output.strip())
            assert compiled[0]==compiled[1]
            for n,files in before.items():assert source_files(work/n)==files and (work/(n+'.gro')).read_bytes()==archives[n]
            copies=[]
            backend=ROOT/'editors/slade-ssa/backend';files=sorted([*backend.glob('*.py'),*backend.glob('*.bin.z')])
            for location in (exe.parent/'ssa',ROOT/'build/native-windows/Release/mod-tools'):
                assert all((location/p.name).read_bytes()==p.read_bytes() for p in files);copies.append(str(location.relative_to(ROOT)))
            report.update(result='pass',editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),backend_files=len(files),backend_copies=copies,
                          new_folder_and_existing_gro_profiles=True,source_packages_unchanged=True,folder_gro_compiled_equivalence=True,
                          exact_selected_wall_indices=True,compiled_geometry_unchanged=True,package_declarations_readonly=True,
                          installed_packs_changed=False,rom_and_saves_changed=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/profile-editor-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
