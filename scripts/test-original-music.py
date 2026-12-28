"""Synthetic original-XM sources, strict native admission and mixer regressions."""
from pathlib import Path
import json, os, runpy, struct, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool, original_music, runtime_mod, source_mod
from test_original_music import soundtrack
from texture_fixtures import ROM

def main():
    with tempfile.TemporaryDirectory(prefix='original-xm-',dir=ROOT/'build') as temporary:
        work=Path(temporary);root=work/'source';identity=soundtrack(root);m=tool.manifest(root)
        mid=m['soundtrack']['music/111'];obj=tool.read_json(root/m['assets'][mid])
        melody=runpy.run_path(str(ROOT/'editors/slade-ssa/examples/modding-showcase/create.py'))['music']()
        tool.write_atomic(root/obj['module'],melody)
        tool.add(root,'music','intro');m=tool.manifest(root);intro=m['id']+':music/intro'
        obj['id']=intro;obj['loop']='finish';tool.write_atomic(root/m['assets'][intro],tool.dump(obj))
        m['soundtrack']['music/132']=intro;tool.write_atomic(root/'mod.json',tool.dump(m))
        entries=original_music.compile_replacements(root,ROM,tool)
        def pack(name,entries,missing=None):
            pkg=runtime_mod.package(entries,'graphics',m['id'],m['release'],m['title'],tool)
            if missing:
                meta=json.loads(pkg['mod.json']);meta['requiredCapabilities'].remove(missing);pkg['mod.json']=tool.dump(meta)
            path=work/(name+'.ssamod');tool.write_zip(path,pkg);return path
        prepared=source_mod.prepare(root,ROM,work/'cache');combined=source_mod.prepare(root,ROM,work/'cache',identity)
        # A full combined source exercises both optional replacement payloads together.
        import shutil,base_graphics
        from png_profile import encode
        mixed=work/'mixed';shutil.copytree(root,mixed);rom=ROM.read_bytes();base_graphics.declare_palettes(mixed,rom,tool)
        art=base_graphics.catalog(rom)['sprite/000'];mixed_m=tool.manifest(mixed);mixed_m['graphics']={'sprite/000':'replacements/sprite.png'}
        pixels=bytearray(art['pixels']);at=next(i for i,p in enumerate(pixels) if p);pixels[at]=1 if pixels[at]!=1 else 2
        tool.write_atomic(mixed/'replacements/sprite.png',encode(art['width'],art['height'],pixels,art['palette'],art.get('masked',False)))
        tool.write_atomic(mixed/'mod.json',tool.dump(mixed_m));combined=source_mod.prepare(mixed,ROM,work/'cache',identity)
        bad=[]
        for name,offset,value in [('magic',0,0),('count',8,25),('reserved',12,1),('empty-record',16,1),
                                  ('offset',32,0),('gain',40,262145),('repeat',44,2),('module',400,0)]:
            edited=dict(entries);blob=bytearray(edited['original-music.bin']);struct.pack_into('<I',blob,offset,value)
            edited['original-music.bin']=bytes(blob);bad.append(pack(name,edited))
        bad.append(pack('missing-cap',entries,'original-xm-v1'))
        edited=dict(entries);edited['original-music.bin']+=b'x';bad.append(pack('trailing',edited))
        all_entries=dict(entries);blob=bytearray(b'SSAXMR01'+struct.pack('<II',24,0)+bytes(384))
        for i in range(24):
            struct.pack_into('<IIII',blob,16+16*i,len(blob),len(melody),65536,1);blob+=melody
        all_entries['original-music.bin']=bytes(blob);full=pack('all-24',all_entries)
        exe=ROOT/'build/native-windows/Release'
        result=subprocess.run([str(exe/'ssa_original_music_check.exe'),str(ROM),prepared['path'],combined['path'],str(full),*map(str,bad)],capture_output=True,text=True,timeout=90)
        print(result.stdout+result.stderr);assert result.returncode==0
        mods=work/'mods';mods.mkdir();tool.pack(root,mods/'a.gro')
        other=work/'other';tool.init(other,'quiet');tool.add(other,'music','replacement');other_m=tool.manifest(other)
        other_mid='quiet:music/replacement';other_obj=tool.read_json(other/other_m['assets'][other_mid]);other_obj.update(module='music/quiet.xm',gain=0.5)
        tool.write_atomic(other/other_obj['module'],melody);tool.write_atomic(other/other_m['assets'][other_mid],tool.dump(other_obj))
        other_m['soundtrack']={'music/111':other_mid};tool.write_atomic(other/'mod.json',tool.dump(other_m));tool.pack(other,mods/'b.gro')
        result=subprocess.run([str(exe/'ssa_graphics_frontend_win32_check.exe'),str(ROM),str(mods),str(work/'profile.bin'),'original-music'],cwd=ROOT,
                              env=dict(os.environ,SSA_PYTHON=sys.executable),capture_output=True,text=True,timeout=180)
        print(result.stdout+result.stderr);assert result.returncode==0
        for path in (root,Path(combined['path'])):
            result=subprocess.run([str(exe/'ssa_native_game.exe'),str(ROM),'--mod',str(path),'--smoke','--mute','--smoke-frames','3'],cwd=work,env=dict(os.environ,SSA_PYTHON=sys.executable),capture_output=True,text=True,timeout=120)
            assert result.returncode==0,result.stdout+result.stderr
        report={'date':'2026-11-05','result':'pass','native':'original XM ownership, layering, mixer, lifecycle and fallback',
                'malformed_packages':len(bad),'maximum_24_tracks':True,'frontend_smoke_launches':2,'threaded_frontend':'layer order, toggles, fallback, custom entry/retry/return, direct combined and decoder ownership','installed_mods_changed':False}
        (ROOT/'analysis/original-music-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
