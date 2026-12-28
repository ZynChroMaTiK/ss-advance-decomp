"""Delivery gate for original-map import: sources, native maps and real editor IO."""
from pathlib import Path
from unittest.mock import patch
import datetime,hashlib,json,os,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import original_maps as importer,ssa_tool as tool,map_compiler
from sprite_editor import source_files
from map_source import parse,KINDS


def main():
    report={'result':'running','date':datetime.date.today().isoformat(),'roadmap_entry_10':'pending-validation'}
    publish=lambda:(ROOT/'analysis/original-map-adaptation-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    try:
        publish();run=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_original_map*.py'],cwd=ROOT,capture_output=True,text=True,timeout=300)
        report['unit_tests']=run.stdout+run.stderr;assert run.returncode==0,report['unit_tests'];publish();print('PASS unit tests',flush=True)
        rom=ROOT/'orig/SSA.gba';rom_hash=hashlib.sha256(rom.read_bytes()).hexdigest()
        with tempfile.TemporaryDirectory(prefix='ssa-original-map-delivery-') as temporary:
            work=Path(temporary);previews=[];report['maps']=[];expected={};first=None
            for index in range(16):
                folder=work/f'map{index:02}';captured={};compile_map=map_compiler.compile_map
                def capture(*args,**kwargs):
                    result=compile_map(*args,**kwargs);captured.update(result);return result
                with patch.object(map_compiler,'compile_map',side_effect=capture):importer.create(folder,'imported',rom,index,tool,'adapted')
                assert captured
                preview=work/f'map{index:02}.zip';tool.write_zip(preview,captured);previews.append(preview)
                detail=tool.read_json(folder/'import/original-map.json');source=parse((folder/'maps/original.udmf').read_text())
                assert detail['compiledPreviewReady'] and not detail['runtimeReady']
                assert len(source['thing'])==detail['importedActors']+1
                for thing in source['thing'][1:]:
                    definition=tool.read_json(folder/tool.manifest(folder)['assets'][thing['user_ssa_definition']])
                    assert thing['type'] in (101,102) and definition['baseType']>0
                    if thing['type']==101:assert definition['health']==0
                if index in (0,6):expected[index]=(source_files(folder),dict(captured))
                if index==0:first=dict(captured)
                report['maps'].append({k:detail[k] for k in ('mapIndex','family','adaptedCells','importedActors','omittedActors','topologyRepairs','conversionChanges','compiledPreview')})
                print('PASS compile map',index,flush=True);publish()
            helper=ROOT/'build/native-windows/Release/ssa_original_map_import_check.exe'
            native=subprocess.run([str(helper),str(rom),*map(str,previews)],capture_output=True,text=True,timeout=300)
            report['native']=native.stdout+native.stderr;assert native.returncode==0,report['native'];print('PASS all native maps/renderers',flush=True)
            bad=[]
            def corrupt(label,entry,offset,data,rehash=False):
                entries=dict(first);blob=bytearray(entries[entry]);blob[offset:offset+len(data)]=data;entries[entry]=bytes(blob)
                if rehash:blob=bytearray(entries['scene.bin']);blob[8:40]=hashlib.sha256(entries['map.wod']).digest();entries['scene.bin']=bytes(blob)
                path=work/(label+'.zip');tool.write_zip(path,entries);bad.append(path)
            corrupt('bad-hash','scene.bin',8,b'\xff'*32)
            flags=struct.unpack_from('<H',first['scene.bin'],50)[0];corrupt('removed-sky-extension','scene.bin',50,struct.pack('<H',flags|1024))
            at=first['scene.bin'].index(b'SSAGAME1');corrupt('actor-overflow','scene.bin',at+8,struct.pack('<H',65))
            at=struct.unpack_from('<I',first['map.wod'],56)[0];corrupt('invalid-vertex','map.wod',at,struct.pack('<H',65535),True)
            native=subprocess.run([str(helper),str(rom),'--reject',*map(str,bad)],capture_output=True,text=True,timeout=60)
            report['malformed_native']=native.stdout+native.stderr;assert native.returncode==0,report['malformed_native']
            exe=ROOT/'build/slade-ssa/bin/Release/SLADE-SSA.exe';results=exe.parent/'ssa-selftest'
            env=dict(os.environ,SSA_PYTHON=sys.executable,SSA_ORIGINAL_MAP_TEST_ROM=str(rom),SSA_ORIGINAL_MAP_TEST_WORK=str(work),SSA_ORIGINAL_MAP_TEST_ADAPTED='1')
            startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            (results/'integration-result.txt').unlink(missing_ok=True)
            native=subprocess.run([str(exe),'--ssa-integration-test','-nosplash'],cwd=exe.parent,env=env,startupinfo=startup,timeout=900)
            detail=(results/'integration-result.txt').read_text() if (results/'integration-result.txt').exists() else 'missing native editor result'
            report['native_editor']=detail;assert native.returncode==0 and detail.startswith('PASS'),detail
            for index in (0,6):
                folder=work/f'native-import-{index}';archive=work/f'native-import-{index}.gro'
                before,compiled=expected[index]
                for source in (folder,archive):
                    after=source_files(source);assert set(after)==set(before)
                    changed={key for key in before if before[key]!=after[key]};assert changed<={'maps/original.udmf'},changed
                restored=work/f'restored-{index}';tool.unpack(archive,restored)
                assert source_files(restored)==source_files(archive)
                assert map_compiler.compile_map(restored,'imported:map/original',tool)==compiled
            backend=ROOT/'editors/slade-ssa/backend';files=[*backend.glob('*.py'),*backend.glob('*.bin.z')]
            for location in (exe.parent/'ssa',ROOT/'build/native-windows/Release/mod-tools'):assert all((location/p.name).read_bytes()==p.read_bytes() for p in files)
            assert hashlib.sha256(rom.read_bytes()).hexdigest()==rom_hash
            report.update(result='pass',roadmap_entry_10='verified-bounded-import',backend_files=len(files),
                native_cell_total=sum(m['adaptedCells'] for m in report['maps']),all_16_native_admitted=True,
                all_original_wall_boundaries_preserved=True,original_map_1_owner_repair_explicit=True,
                geometry_draft_compatibility=True,actor_source_definitions_and_positions_editable=True,
                egypt_rome_folder_gro_map_save=True,source_restore_and_runtime_bytes_identical=True,
                original_scripts_executed=False,lossless_behavioral_conversion=False,full_manual_playthrough=False,
                installed_packs_changed=False,rom_and_saves_changed=False,
                editor_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),native_helper_sha256=hashlib.sha256(helper.read_bytes()).hexdigest(),
                backend_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in files})
    except Exception as error:report.update(result='fail',error=str(error));raise
    finally:publish()
    print('PASS original map importer delivery gate',flush=True)


if __name__=='__main__':main()
