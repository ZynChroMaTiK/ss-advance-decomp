"""Legacy texture sources and canonical graphics share one prepared consumer."""
import hashlib,json,os,subprocess,sys,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,base_textures,base_graphics,source_mod
from texture_fixtures import ROM,paint
from png_profile import encode

def main():
    report={'result':'running'}
    try:
        with tempfile.TemporaryDirectory(prefix='unified-graphics-',dir=ROOT/'build') as temp:
            work=Path(temp);mods=work/'mods';mods.mkdir();before=hashlib.sha256(ROM.read_bytes()).hexdigest()
            for family in ('egypt','rome'):
                root=work/family;base_textures.create(root,family,ROM,family,tool);paint(root,1)
                # Browser gets one old source and one physically converted .gro.
                archive=mods/('a-egypt.gro' if family=='egypt' else 'b-rome.gro')
                if family=='egypt':tool.pack(root,archive)
                else:base_graphics.convert(root,archive,ROM,tool)
            shared=work/'shared';tool.init(shared,'shared');base_graphics.declare_palettes(shared,ROM.read_bytes(),tool)
            im=base_graphics.catalog(ROM.read_bytes())['menu/00'];pixels=bytearray(im['pixels']);pixels[0]^=1
            path='graphics/menu.png';tool.write_atomic(shared/path,encode(im['width'],im['height'],pixels,im['palette']))
            m=tool.manifest(shared);m['graphics']={'menu/00':path};tool.save_manifest(shared,m);tool.pack(shared,mods/'z-shared.gro')
            profile=work/'save.dat';profile.write_bytes(b'normal profile sentinel')
            result=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_frontend_win32_check.exe'),str(ROM),str(mods),str(profile),'walls'],cwd=ROOT,capture_output=True,text=True,timeout=120,env=dict(os.environ,SSA_PYTHON=sys.executable))
            print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
            assert profile.read_bytes()==b'normal profile sentinel' and hashlib.sha256(ROM.read_bytes()).hexdigest()==before
            report.update(result='pass',native=result.stdout.strip(),legacy_and_canonical_sources=True,egypt_rome_coexist=True,chapter_selection=True,shared_graphics_coexist=True,normal_save_and_rom_unchanged=True)
    finally:(ROOT/'analysis/unified-graphics-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
