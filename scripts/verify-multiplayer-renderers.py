"""Local renderer selection and live deathmatch/co-op checks, with fresh evidence."""
from pathlib import Path
import argparse,hashlib,json,os,socket,subprocess,time

ROOT=Path(__file__).resolve().parents[1]


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--evidence-dir',type=Path,required=True)
    parser.add_argument('--native',type=Path,default=ROOT/'build/native-windows/Release')
    parser.add_argument('--no-vulkan',type=Path,default=ROOT/'build/coop-lobby-2026-12-23/no-vulkan/Release')
    parser.add_argument('--fixtures',type=Path,default=ROOT/'build/coop-lobby-2026-12-23/final-checks-04')
    args=parser.parse_args();out=args.evidence_dir.resolve();out.mkdir(parents=True,exist_ok=False)
    rom=ROOT/'orig/SSA.gba';fixtures=[args.fixtures.resolve()/f'network-{n}-{int(n==2)}.zip' for n in (2,16)]
    digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
    protected=[rom,*fixtures,*ROOT.glob('*.dat*'),*(p for p in (ROOT/'mods').rglob('*') if p.is_file())]
    before={str(p):digest(p) for p in protected};report={'result':'running','runs':[]}
    (out/'preservation-before.json').write_text(json.dumps(before,indent=2)+'\n')
    env=dict(os.environ,SSA_VULKAN_VALIDATION='1',VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT')
    try:
        for label,base in [('main',args.native.resolve()),('no-vulkan',args.no_vulkan.resolve())]:
            cases=[('menu','ssa_native_menu_check.exe',[rom]),('deathmatch','ssa_multiplayer_win32_check.exe',[rom])]
            if label=='main':cases[:0]=[('multiplayer-menu','ssa_menu_multiplayer_check.exe',[rom]),('arena-menu','ssa_arena_selection_menu_check.exe',[rom])]
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
                sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
            cases.append(('coop','ssa_coop_frontend_check.exe',[rom,*fixtures,port,out/(label+'-coop')/'setup.bmp']))
            for name,exe,extra in cases:
                work=out/(label+'-'+name);(work/'build/net-check').mkdir(parents=True)
                start=time.perf_counter()
                result=subprocess.run([str(base/exe),*map(str,extra)],cwd=work,env=env,capture_output=True,text=True,timeout=240)
                (work/'native.log').write_text(result.stdout+result.stderr,encoding='utf-8')
                report['runs'].append({'name':label+'-'+name,'code':result.returncode,'seconds':time.perf_counter()-start,'binary':digest(base/exe)})
                if result.returncode or 'Validation Error' in result.stderr:raise RuntimeError('Failed '+label+'-'+name)
                print('PASS',label,name,flush=True)
        if before!={str(p):digest(p) for p in protected}:raise RuntimeError('Protected input changed')
        report.update(result='pass',protected_files_unchanged=len(before))
    except Exception as error:
        report.update(result='fail',error=str(error));raise
    finally:(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':main()
