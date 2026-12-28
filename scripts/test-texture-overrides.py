"""Compile original wall replacements and verify isolated native consumers."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import base_textures as base
import ssa_tool as tool
from texture_fixtures import project,ROM

def main():
    build=ROOT/'build';exe=build/'native-windows/Release';evidence={'result':'running','checks':[]}
    original=hashlib.sha256(ROM.read_bytes()).hexdigest()
    def run(args,cwd=ROOT,expected=0):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=120)
        output=result.stdout+result.stderr;evidence['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        assert result.returncode==expected,output
        print(output.strip())
        return output
    try:
        with tempfile.TemporaryDirectory(prefix='texture-validation-',dir=build) as temporary:
            work=Path(temporary);invalid_count=0
            # Sentinels detect accidental profile/preferences writes by frontend previews.
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):(work/name).write_bytes(b'untouched preview sentinel')
            for family,level in (('egypt',0),('rome',6)):
                source=project(work/family,family);output=build/f'ssa-{family}-texture-preview.zip'
                backend=build/'slade-ssa/bin/Release/ssa/ssa_tool.py'
                run([sys.executable,backend,'compile-texture-overrides',source,'--rom',ROM,'--output',output])
                entries=base.compile_overrides(source,ROM,tool);assert output.read_bytes()==tool.zip_bytes(entries)
                binary=entries['overrides.bin'];bad=[]
                changes=[('magic',0,b'BADTEX01'),('family',8,struct.pack('<H',2)),('empty',10,b'\0\0'),('count',10,b'\xff\xff'),
                         ('reserved',12,b'\1'),('rom-pin',16,b'\0'),('palette',48,bytes([binary[48]^1])),
                         ('index',560,b'\xff\xff'),('name',562,b'BADNAME!'),('dimensions',570,b'\0\0'),('bytes',574,b'\0\0\0\0')]
                second=578+struct.unpack_from('<I',binary,574)[0];changes.append(('duplicate',second,b'\0\0'))
                for name,at,replacement in changes:
                    data=bytearray(binary);data[at:at+len(replacement)]=replacement
                    e=dict(entries);e['overrides.bin']=bytes(data);path=work/f'{family}-{name}.zip';tool.write_zip(path,e);bad.append(path)
                for name,mutate in [('truncated',lambda e:e.__setitem__('overrides.bin',binary[:-1])),
                                    ('trailing',lambda e:e.__setitem__('overrides.bin',binary+b'0')),
                                    ('profile',lambda e:e.__setitem__('preview.json',base.PROFILE+b' ')),
                                    ('extra-entry',lambda e:e.__setitem__('extra',b'0'))]:
                    e=dict(entries);mutate(e);path=work/f'{family}-{name}.zip';tool.write_zip(path,e);bad.append(path)
                raw=bytearray(output.read_bytes());raw[100]^=1;path=work/f'{family}-crc.zip';path.write_bytes(raw);bad.append(path)
                path=work/f'{family}-zip-trailing.zip';path.write_bytes(output.read_bytes()+b'0');bad.append(path)
                invalid_count+=len(bad)
                run([exe/'ssa_texture_overrides_check.exe',ROM,output,*bad])
                common=[exe/'ssa_native_game.exe',ROM,'--texture-overrides',output,'--level',str(level),'--smoke','--smoke-frames','2','--mute','--resolution','480x320']
                for renderer,options in [('software',[]),('original',['--original-renderer']),('vulkan',['--vulkan'])]:
                    log=run([*common,*options,'--snapshot',work/f'{family}-{renderer}.bmp'],work)
                    assert 'Original wall texture preview:' in log
                    assert 'Vulkan hardware unavailable' not in log,'Vulkan smoke fell back instead of validating hardware'
                wrong=list(common);wrong[5]=str(6 if level==0 else 0);run(wrong,work,expected=1)
                run([*common,'--save-file',work/'forbidden.dat'],work,expected=2)
                assert not (work/'forbidden.dat').exists()
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):
                assert (work/name).read_bytes()==b'untouched preview sentinel'
            assert hashlib.sha256(ROM.read_bytes()).hexdigest()==original
            evidence.update(result='pass',invalid_packages=invalid_count,paired_native_frames=120,
                            families=['egypt','rome'],renderers=['software','original','vulkan'],rom_sha256=original,
                            original_profile_files_unchanged=True,scope='original-wall-texture-preview; no full campaign playthrough')
    finally:
        (ROOT/'analysis/modding-texture-overrides-validation.json').write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':main()
