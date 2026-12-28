"""Custom arena mode agreement, hidden menu re-entry and real game processes."""
from pathlib import Path
import copy,hashlib,json,os,socket,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler
from test_arena_preview import fixture
from png_profile import encode

def main():
    output=ROOT/'build/custom-arena-network';output.mkdir(exist_ok=True)
    native=ROOT/'build/native-windows/Release'
    def run(args,name):
        r=subprocess.run(list(map(str,args)),capture_output=True,text=True,timeout=180)
        (output/(name+'.log')).write_text(r.stdout+r.stderr);print(r.stdout+r.stderr,flush=True)
        assert r.returncode==0,(name,r.returncode);return r.stdout.strip()
    with tempfile.TemporaryDirectory(dir=output) as tmp:
        work=Path(tmp);root=work/'source';fixture(root,True);entries=map_compiler.compile_arena(root,'arena:map/first',tool)
        good=output/'good.zip';tool.write_zip(good,entries)
        repacked=output/'repacked.zip'
        with zipfile.ZipFile(repacked,'w',compression=zipfile.ZIP_STORED) as z:
            for name in sorted(entries):
                i=zipfile.ZipInfo(name,(2001,2,3,4,5,6));i.external_attr=0o100644<<16;z.writestr(i,entries[name])
        changed=copy.deepcopy(entries);a=bytearray(changed['starts.bin']);struct.pack_into('<H',a,16+15*8+4,17);changed['starts.bin']=bytes(a)
        starts=output/'different-starts.zip';tool.write_zip(starts,changed)
        solo_entries=copy.deepcopy(entries);solo_entries['starts.bin']=b'SSAAST01'+struct.pack('<HHI',1,1,0)+entries['starts.bin'][16:24]
        solo=output/'solo.zip';tool.write_zip(solo,solo_entries)
        palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
        tool.write_atomic(root/'images/next.png',encode(64,64,bytes([9])*4096,palette))
        pixels=output/'different-pixels.zip';tool.write_zip(pixels,map_compiler.compile_arena(root,'arena:map/first',tool))
        bad=copy.deepcopy(entries);a=bytearray(bad['starts.bin']);a[12]=1;bad['starts.bin']=bytes(a)
        invalid=output/'invalid.zip';tool.write_zip(invalid,bad)
        network=run([native/'ssa_custom_arena_session_check.exe'],'session')
        menus=run([native/'ssa_custom_arena_win32_check.exe',ROOT/'orig/SSA.gba',good,repacked,solo],'menus')
        sessions=[];env=dict(os.environ,LOCALAPPDATA=str(work/'local-app-data'))
        def peers(name,paths,matching=True):
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            processes=[];streams=[]
            try:
                for peer,path in enumerate(paths):
                    role=['--host',str(len(paths))] if not peer else ['--join','127.0.0.1']
                    renderer=['--original-renderer'] if peer%3==0 else ['--vulkan'] if peer%3==1 else []
                    command=[str(native/'ssa_native_game.exe'),str(ROOT/'orig/SSA.gba'),*role,'--arena-preview',str(path),'--port',str(port),'--name',f'Custom{peer}',
                             '--net-frames','180','--resolution','320x240','--mute',*renderer]
                    stream=(output/f'{name}-{peer}.log').open('w');streams.append(stream)
                    start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
                    processes.append(subprocess.Popen(command,cwd=work,env=env,stdout=stream,stderr=subprocess.STDOUT,startupinfo=start))
                codes=[p.wait(timeout=100) for p in processes]
            finally:
                for p in processes:
                    if p.poll() is None:p.terminate();p.wait(timeout=10)
                for stream in streams:stream.close()
            logs=[(output/f'{name}-{i}.log').read_text() for i in range(len(paths))]
            if matching:assert codes==[0]*len(paths) and all('180 synchronized simulation ticks' in t for t in logs),(codes,logs)
            else:assert all(c!=0 for c in codes) and all('mod mismatch' in t for t in logs) and all('synchronized simulation ticks' not in t for t in logs),(codes,logs)
            sessions.append(dict(name=name,players=len(paths),matching=matching,exit_codes=codes));print('PASS processes',name,codes,flush=True)
        peers('two-matching',[good,repacked]);peers('four-matching',[good,repacked,good,repacked])
        peers('different-starts',[good,starts],False);peers('different-pixels',[good,pixels],False)
        rejections=[]
        for name,args in [('capacity',['--host','2','--arena-preview',str(solo)]),('invalid',['--host','1','--arena-preview',str(invalid)]),
                          ('no-role',['--arena-preview',str(good)]),('mixed',['--host','1','--arena-preview',str(good),'--mod',str(good)])]:
            r=subprocess.run([str(native/'ssa_native_game.exe'),str(ROOT/'orig/SSA.gba'),*args,'--mute'],cwd=work,env=env,capture_output=True,text=True,timeout=30)
            assert r.returncode!=0,(name,r.stdout,r.stderr)
            if name in ('capacity','invalid'):assert 'Custom arena preview rejected' in r.stderr
            rejections.append(name)
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        assert not any(work.glob('save.dat*')) and not (work/'scores.dat').exists()
        report=dict(result='pass',status='entry16 partial: v1 custom arena preview networking/menu regression; v2 original items have a separate gate',
                    network=network,menus=menus,separate_process_sessions=sessions,cli_rejections=rejections,
                    backend_files=len(files),backend_distributions_identical=True,no_save_files=True,
                    executable_sha256={name:hashlib.sha256((native/name).read_bytes()).hexdigest() for name in ('ssa_native_game.exe','ssa_custom_arena_session_check.exe','ssa_custom_arena_win32_check.exe')},
                    limitations='Local UDP, geometry/scenery fixtures only; original-item fixtures have a separate gate. Runtime mod registration, source launch and SLADE Compile/Play Arena remain pending.')
        (ROOT/'analysis/custom-arena-network-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
