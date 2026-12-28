"""Reproducible private custom-arena compiler/native milestone gate."""
from pathlib import Path
import copy,hashlib,json,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source
from test_arena_preview import fixture
from map_fixtures import text

def main():
    output=ROOT/'build/custom-arena-preview';output.mkdir(exist_ok=True)
    unit=subprocess.run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_preview.py'],cwd=ROOT,capture_output=True,text=True,timeout=180)
    (output/'source.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work=Path(tmp);good=[]
        for convex in (False,True):
            root=work/('convex' if convex else 'bsp');source=fixture(root,convex)
            entries=map_compiler.compile_arena(root,'arena:map/first',tool)
            path=output/('convex.zip' if convex else 'bsp.zip');tool.write_zip(path,entries);good.append(path)
            before={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()}
            archive=work/(root.name+'.gro');restored=work/(root.name+'-restored')
            tool.pack(root,archive);tool.unpack(archive,restored)
            assert map_compiler.compile_arena(restored,'arena:map/first',tool)==entries
            exported=work/(root.name+'-cli.zip')
            cli=subprocess.run([sys.executable,str(ROOT/'editors/slade-ssa/backend/ssa_tool.py'),'compile-arena',str(root),'--map-id','arena:map/first','--output',str(exported)],capture_output=True,text=True,timeout=90)
            assert cli.returncode==0 and exported.read_bytes()==path.read_bytes(),cli.stdout+cli.stderr
            assert before=={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()}
        limited=copy.deepcopy(entries);limited['starts.bin']=b'SSAAST01'+struct.pack('<HHI',1,1,0)+entries['starts.bin'][16:24]
        path=output/'solo.zip';tool.write_zip(path,limited);good.append(path)
        rejected=[]
        for kind in ('magic','empty','too-many','short','extra','reserved','heading','marker-flags','outside','wall','overlap','diagonal','prop','first','singleplayer'):
            candidate=copy.deepcopy(entries);a=bytearray(candidate['starts.bin'])
            if kind=='magic':a[7]=ord('2')
            elif kind=='empty':struct.pack_into('<H',a,8,0)
            elif kind=='too-many':struct.pack_into('<HH',a,8,17,17)
            elif kind=='short':a=a[:-1]
            elif kind=='extra':a+=b'\0'
            elif kind=='reserved':a[12]=1
            elif kind=='heading':struct.pack_into('<H',a,28,256)
            elif kind=='marker-flags':a[30]=1
            elif kind=='outside':struct.pack_into('<h',a,24,-128)
            elif kind=='wall':struct.pack_into('<h',a,24,32)
            elif kind=='overlap':a[24:32]=a[16:24]
            elif kind=='diagonal':struct.pack_into('<hh',a,24,200,200)
            elif kind=='prop':struct.pack_into('<hh',a,24,512,512)
            elif kind=='first':struct.pack_into('<h',a,16,256)
            candidate['starts.bin']=bytes(a)
            if kind=='singleplayer':del candidate['starts.bin']
            path=output/f'reject-{kind}.zip';tool.write_zip(path,candidate);rejected.append(path)
        # Valid campaign actor data must not sneak through the shared map reader.
        source['thing']=[dict(source['thing'][0],type=1),source['thing'][-1]]
        tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
        p=root/'definitions/map/first.map.json';m=tool.read_json(p)
        m['gameplay']['actors']=[dict(type=26,x=512,y=768,angle=0)];tool.write_atomic(p,tool.dump(m))
        candidate=map_compiler.compile_map(root,'arena:map/first',tool,campaign=True);candidate['starts.bin']=entries['starts.bin']
        path=output/'reject-actors.zip';tool.write_zip(path,candidate);rejected.append(path)
        exe=ROOT/'build/native-windows/Release/ssa_custom_arena_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,good+rejected)],capture_output=True,text=True,timeout=180)
        (output/'native.log').write_text(r.stdout+r.stderr);print(r.stdout+r.stderr,flush=True);assert r.returncode==0,r.returncode
        report=dict(result='pass',status='entry16 partial: v1 geometry/scenery foundation regression; network and item extensions have separate gates',
                    source_tests=7,native=r.stdout.strip(),rejected_native_cases=len(rejected),
                    gro_roundtrips=2,cli_exports_identical=True,source_files_preserved=True,
                    executable_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
                    fixture_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in good},
                    limitations='V1 foundation gate only. V2 original items and custom-preview networking have separate gates; runtime package/source/editor launch integration remains pending.')
        (ROOT/'analysis/custom-arena-preview-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
