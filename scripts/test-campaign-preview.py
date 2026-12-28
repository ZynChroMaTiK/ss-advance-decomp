"""Compile and play custom campaign fixtures; never play original campaign maps."""
import hashlib
import ctypes
import io
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zipfile

ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import campaign_compiler
from campaign_fixtures import campaign


def main():
    build=ROOT/'build';exe=build/'native-windows/Release';evidence={'result':'running','profile':'ssa.campaign-preview/1','checks':[]}
    def run(args,cwd=ROOT,success=True,contains=None):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=120)
        output=result.stdout+result.stderr
        evidence['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        assert (result.returncode==0)==success,output
        if contains:assert contains in output,output
        print(output.strip());return output
    try:
        with tempfile.TemporaryDirectory(prefix='campaign-validation-',dir=build) as temporary:
            work=Path(temporary);project=work/'project';identity=campaign(project)
            preview=build/'ssa-campaign-preview.zip';entries=campaign_compiler.compile_campaign(project,identity,tool)
            packaged=build/'slade-ssa/bin/Release/ssa/ssa_tool.py'
            run([sys.executable,packaged,'campaigns',project],contains=identity)
            run([sys.executable,packaged,'compile-campaign',project,'--campaign-id',identity,'--output',preview],contains='Compiled campaign preview')
            assert preview.read_bytes()==tool.zip_bytes(entries)
            tool.refresh_resources(project);tool.pack(project,build/'ssa-campaign-preview.ssaproj')
            bad=[]
            def invalid(name,values):
                path=work/(name+'.zip');tool.write_zip(path,values);bad.append(path)
            for name,offset,value in [('route',402,b'\0\0'),('start-exit',400,b'\0\0'),('outside-exit',400,b'\xff\xff'),('reserved',12,b'\x01'),('carry',10,b'\x02')]:
                changed=dict(entries);meta=bytearray(changed['campaign.bin']);meta[offset:offset+len(value)]=value;changed['campaign.bin']=bytes(meta);invalid(name,changed)
            changed=dict(entries);changed['maps/001.zip']=b'invalid future map';invalid('future-map',changed)
            changed=dict(entries)
            with zipfile.ZipFile(io.BytesIO(changed['maps/001.zip'])) as archive:
                inner={name:archive.read(name) for name in archive.namelist()}
            # Palette starts at scene offset 52 (after fixed map/start header).
            scene=bytearray(inner['scene.bin']);scene[52]^=1;inner['scene.bin']=bytes(scene)
            changed['maps/001.zip']=tool.zip_bytes(inner);invalid('mixed-palette',changed)
            changed=dict(entries);changed['extra.bin']=b'hidden';invalid('extra',changed)
            path=work/'trailing.zip';path.write_bytes(preview.read_bytes()+b'extra');bad.append(path)
            run([exe/'ssa_campaign_preview_check.exe',ROOT/'orig/SSA.gba',preview,*bad])
            definition=project/'definitions/campaign/main.campaign.json';obj=tool.read_json(definition);obj['inventoryCarry']=False;definition.write_bytes(tool.dump(obj))
            reset=work/'reset.zip';campaign_compiler.export(project,identity,reset,tool)
            run([exe/'ssa_campaign_preview_check.exe',ROOT/'orig/SSA.gba',reset])
            # Real frontend with original-profile sentinels and persistent entry resume.
            sentinels={name:b'original profile sentinel '+name.encode() for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat')}
            for name,value in sentinels.items():(work/name).write_bytes(value)
            saves=work/'checkpoints'
            args=[exe/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--campaign-preview',preview,'--campaign-save-dir',saves,'--smoke','--mute','--campaign-walk-test','--smoke-frames']
            run([*args,'1'],work,contains='map 1/2')
            checkpoint=next(saves.glob('*.ssacp'));assert len(checkpoint.read_bytes())==128
            run([*args,'65'],work,contains='entered map 2/2')
            assert struct.unpack_from('<HB',checkpoint.read_bytes(),40)==(1,0)
            run([*args,'600'],work,contains='map 2/2')
            saved=checkpoint.read_bytes();assert struct.unpack_from('<HB',saved,40)==(1,1)
            run([*args,'1'],work,contains='already complete');assert checkpoint.read_bytes()==saved
            run([*args,'1','--campaign-new'],work,contains='map 1/2');assert struct.unpack_from('<HB',checkpoint.read_bytes(),40)==(0,0)
            corrupt=b'corrupt';checkpoint.write_bytes(corrupt)
            run([*args,'1'],work,success=False,contains='checkpoint rejected');assert checkpoint.read_bytes()==corrupt
            run([*args,'1','--campaign-new'],work,contains='map 1/2')
            # Exclusive session lock and atomic replacement failure retain prior bytes.
            kernel=ctypes.WinDLL('kernel32',use_last_error=True)
            kernel.CreateFileW.argtypes=[ctypes.c_wchar_p,ctypes.c_uint32,ctypes.c_uint32,ctypes.c_void_p,ctypes.c_uint32,ctypes.c_uint32,ctypes.c_void_p]
            kernel.CreateFileW.restype=ctypes.c_void_p;kernel.CloseHandle.argtypes=[ctypes.c_void_p]
            lock=Path(str(checkpoint)+'.lock')
            handle=kernel.CreateFileW(str(lock),0x80000000,0,None,4,0,None)
            assert handle!=ctypes.c_void_p(-1).value
            before=checkpoint.read_bytes()
            try:run([*args,'1'],work,success=False,contains='locked or unavailable')
            finally:kernel.CloseHandle(handle);lock.unlink()
            assert checkpoint.read_bytes()==before
            handle=kernel.CreateFileW(str(checkpoint),0x80000000,1,None,3,0,None)
            assert handle!=ctypes.c_void_p(-1).value
            try:run([*args,'1'],work,success=False,contains='Could not establish campaign entry checkpoint')
            finally:kernel.CloseHandle(handle)
            assert checkpoint.read_bytes()==before
            # Changed content gets a distinct content-bound checkpoint.
            changed=dict(entries);meta=bytearray(changed['campaign.bin']);meta[144]=ord('A');changed['campaign.bin']=bytes(meta)
            changed_path=work/'changed.zip';tool.write_zip(changed_path,changed)
            other=list(args);other[3]=changed_path;run([*other,'1'],work,contains='map 1/2')
            assert len(list(saves.glob('*.ssacp')))==2
            for name,value in sentinels.items():assert (work/name).read_bytes()==value,name
            assert not list(saves.glob('*.tmp-*')) and not list(saves.glob('*.lock'))
            evidence.update(result='pass',invalid_packages=len(bad),original_profiles_unchanged=list(sentinels),preview_sha256=hashlib.sha256(preview.read_bytes()).hexdigest())
    finally:
        (ROOT/'analysis/modding-campaign-preview-validation.json').write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':main()
