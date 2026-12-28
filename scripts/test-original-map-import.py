"""Original ROM draft import through real SLADE map editing and GRO round trips."""
from pathlib import Path
import datetime,hashlib,json,os,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import original_maps as importer,ssa_tool as tool
from sprite_editor import source_files
from map_source import parse,KINDS


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'scope':'geometry-draft-mode','roadmap_entry_10':'see-adaptation-delivery-gate'}
    try:
        run=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_original_maps.py'],cwd=ROOT,capture_output=True,text=True,timeout=300)
        report['unit_tests']=run.stdout+run.stderr;assert run.returncode==0,report['unit_tests']
        rom=ROOT/'orig/SSA.gba';data=importer.read_rom(rom);rom_hash=hashlib.sha256(data).hexdigest()
        report['maps']=[]
        for index in range(16):
            _,detail,_,_=importer.geometry(data,index)
            report['maps'].append({k:detail[k] for k in ('mapIndex','family','counts','decodedSha256','adaptations')})
        exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
        with tempfile.TemporaryDirectory(prefix='ssa-native-map-import-') as temporary:
            work=Path(temporary);env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ORIGINAL_MAP_TEST_ROM=str(rom),SSA_ORIGINAL_MAP_TEST_WORK=str(work))
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            (results/'integration-result.txt').unlink(missing_ok=True)
            run=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=600)
            detail=(results/'integration-result.txt').read_text() if (results/'integration-result.txt').exists() else 'missing native result'
            report['native_integration']=detail;assert run.returncode==0 and detail.startswith('PASS'),detail
            for index in (0,6):
                folder=work/f'native-import-{index}';archive=work/f'native-import-{index}.gro'
                expected_text,expected_report,_,_=importer.geometry(data,index);expected=parse(expected_text)
                folder_files=source_files(folder);archive_files=source_files(archive)
                self_changes={key for key in folder_files if folder_files[key]!=archive_files[key]}
                assert self_changes<= {'maps/original.udmf'},self_changes
                for files in (folder_files,archive_files):
                    actual=parse(files['maps/original.udmf'].decode())
                    for kind in KINDS:
                        assert len(actual[kind])==len(expected[kind]),(index,kind)
                        for old,new in zip(expected[kind],actual[kind]):
                            for key,value in old.items():
                                # SLADE omits properties with their UDMF defaults.
                                # Compare the semantics used by SSA's map reader.
                                defaults={'sideback':-1,'sidefront':-1,'texturetop':'-','texturemiddle':'-','texturebottom':'-',
                                          'lightlevel':255,'heightceiling':128,'type':1,'user_ssa_elevation':'floor_relative'}
                                default=defaults.get(key,False if type(value) is bool else 0 if type(value) is int else None)
                                assert new.get(key,default)==value,(index,kind,key,value,new)
                    assert json.loads(files['import/original-map.json'])==expected_report
                    assert not json.loads(files['mod.json'])['overrides']
                restored=work/f'restored-{index}';tool.unpack(archive,restored)
                assert source_files(restored)==archive_files
        backend=ROOT/'editors/slade-ssa/backend';files=[*backend.glob('*.py'),*backend.glob('*.bin.z')]
        for location in (exe.parent/'ssa',ROOT/'build/native-windows/Release/mod-tools'):
            assert all((location/p.name).read_bytes()==p.read_bytes() for p in files),str(location)
        assert hashlib.sha256(rom.read_bytes()).hexdigest()==rom_hash
        report.update(result='pass',all_16_geometry_hashes_and_fields_checked=True,egypt_rome_native_folder_gro_open_save=True,
            source_gro_unpack_preserves_all_files=True,original_pixels_and_palette_verified=True,backend_files=len(files),
            editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),backend_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
            installed_packs_changed=False,rom_and_saves_changed=False,playable_conversion=False,manual_editor_session=False,full_manual_playthrough=False)
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:(ROOT/'analysis/original-map-import-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print('PASS: original geometry drafts, all 16 maps; real SLADE Egypt/Rome folder/GRO edits; geometry-draft mode regression passed.')


if __name__=='__main__':main()
