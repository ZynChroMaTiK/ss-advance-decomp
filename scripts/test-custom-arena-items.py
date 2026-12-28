"""Original pickup placement and ROM item-pad schedules in private arenas."""
from pathlib import Path
import copy,hashlib,json,os,socket,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler
from test_arena_items import item_fixture

def main():
    output=ROOT/'build/custom-arena-items';output.mkdir(exist_ok=True)
    native=ROOT/'build/native-windows/Release'
    def run(args,name,timeout=240):
        r=subprocess.run(list(map(str,args)),cwd=ROOT,capture_output=True,text=True,timeout=timeout)
        (output/(name+'.log')).write_text(r.stdout+r.stderr);print(name,r.returncode,flush=True)
        assert r.returncode==0,r.stdout+r.stderr
        return r.stdout.strip()
    for pattern,name in (('test_arena_preview.py','source-preview'),('test_arena_items.py','source-items')):
        run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p',pattern],name)
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work=Path(tmp);good=[]
        for convex in (False,True):
            for schedule in range(12,16):
                root=work/f'source-{convex}-{schedule}';item_fixture(root,convex,schedule)
                entries=map_compiler.compile_arena(root,'arena:map/first',tool)
                path=output/f'items-{convex}-{schedule}.zip';tool.write_zip(path,entries);good.append(path)
                if schedule==12:
                    before={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()}
                    archive=work/f'{convex}.gro';restored=work/f'restored-{convex}'
                    tool.pack(root,archive);tool.unpack(archive,restored)
                    assert map_compiler.compile_arena(restored,'arena:map/first',tool)==entries
                    exported=work/f'cli-{convex}.zip'
                    run([sys.executable,ROOT/'editors/slade-ssa/backend/ssa_tool.py','compile-arena',root,'--map-id','arena:map/first','--output',exported],f'cli-{convex}')
                    assert exported.read_bytes()==path.read_bytes()
                    assert before=={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()}
        rejected=[]
        for kind in ('v1-actors','missing-schedule','unknown-schedule','too-many-pads','short','pad-flags','pad-heading','pad-wall','pad-prop','pad-duplicate',
                     'enemy','ankh','activation','kill-delay','tick-delay','health-override'):
            bad=copy.deepcopy(entries);a=bytearray(bad['starts.bin']);scene=bytearray(bad['scene.bin']);actor=scene.index(b'SSAGAME1')+4204
            if kind=='v1-actors':a[:8]=b'SSAAST01';a[12:16]=bytes(4);a=a[:144]
            elif kind=='missing-schedule':struct.pack_into('<H',a,14,0)
            elif kind=='unknown-schedule':struct.pack_into('<H',a,14,16)
            elif kind=='too-many-pads':struct.pack_into('<H',a,12,65)
            elif kind=='short':a=a[:-1]
            elif kind=='pad-flags':a[150]=1
            elif kind=='pad-heading':struct.pack_into('<H',a,148,256)
            elif kind=='pad-wall':struct.pack_into('<h',a,144,32)
            elif kind=='pad-prop':struct.pack_into('<hh',a,144,512,512)
            elif kind=='pad-duplicate':a[152:160]=a[144:152]
            elif kind=='enemy':struct.pack_into('<H',scene,actor+4,6)
            elif kind=='ankh':struct.pack_into('<H',scene,actor+4,48)
            elif kind=='activation':struct.pack_into('<H',scene,actor+8,0)
            elif kind=='kill-delay':struct.pack_into('<H',scene,actor+10,1)
            elif kind=='tick-delay':struct.pack_into('<H',scene,actor+12,1)
            else:struct.pack_into('<H',scene,actor+14,100)
            bad['starts.bin']=bytes(a);bad['scene.bin']=bytes(scene)
            path=output/f'reject-{kind}.zip';tool.write_zip(path,bad);rejected.append(path)
        result=run([native/'ssa_custom_arena_items_check.exe',ROOT/'orig/SSA.gba',*good,*rejected],'native')
        if '--native-only' in sys.argv:return
        sessions=[];env=dict(os.environ,LOCALAPPDATA=str(work/'local-app-data'))
        def peers(name,paths,matching=True):
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            processes=[];streams=[]
            try:
                for peer,path in enumerate(paths):
                    role=['--host',str(len(paths))] if not peer else ['--join','127.0.0.1']
                    renderer=['--original-renderer'] if peer%3==0 else ['--vulkan'] if peer%3==1 else []
                    args=[str(native/'ssa_native_game.exe'),str(ROOT/'orig/SSA.gba'),*role,'--arena-preview',str(path),'--port',str(port),
                          '--net-frames','1000','--resolution','320x240','--mute',*renderer]
                    stream=(output/f'{name}-{peer}.log').open('w');streams.append(stream)
                    start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
                    processes.append(subprocess.Popen(args,cwd=work,env=env,stdout=stream,stderr=subprocess.STDOUT,startupinfo=start))
                codes=[p.wait(timeout=120) for p in processes]
            finally:
                for p in processes:
                    if p.poll() is None:p.terminate();p.wait(timeout=10)
                for stream in streams:stream.close()
            logs=[(output/f'{name}-{i}.log').read_text() for i in range(len(paths))]
            if matching:assert codes==[0]*len(paths) and all('1000 synchronized simulation ticks' in t for t in logs),(codes,logs)
            else:assert all(c!=0 for c in codes) and all('mod mismatch' in t for t in logs),(codes,logs)
            sessions.append(dict(name=name,players=len(paths),matching=matching,exit_codes=codes));print(name,codes,flush=True)
        peers('two-items',[good[0]]*2);peers('four-items',[good[4]]*4)
        peers('schedule-mismatch',[good[4],good[5]],False)
        # A valid v1 geometry preview must fail the v2 item-capability agreement.
        from test_arena_preview import fixture
        plain=work/'plain';fixture(plain,True);path=output/'geometry-only.zip';tool.write_zip(path,map_compiler.compile_arena(plain,'arena:map/first',tool))
        peers('capability-mismatch',[good[4],path],False)
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        assert not any(work.glob('save.dat*')) and not (work/'scores.dat').exists()
        report=dict(result='pass',status='entry16 partial: original arena pickups and item pads delivered in private previews',source_tests=14,
                    native=result,native_fixtures=8,rejected_native_cases=len(rejected),gro_roundtrips=2,cli_exports_identical=True,source_files_preserved=True,
                    separate_process_sessions=sessions,backend_files=len(files),backend_distributions_identical=True,no_save_files=True,
                    executable_sha256={name:hashlib.sha256((native/name).read_bytes()).hexdigest() for name in ('ssa_native_game.exe','ssa_custom_arena_items_check.exe')},
                    limitations='Local UDP only. No custom pickup effects or schedules, enemies, controllers, hazards, loadouts or audio. Runtime package registration, source launch and SLADE Compile/Play Arena remain pending.')
        (ROOT/'analysis/custom-arena-items-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
