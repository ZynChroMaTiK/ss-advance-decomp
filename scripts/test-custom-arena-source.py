"""Saved source arenas: frozen compilation, managed leases and real frontend play."""
from pathlib import Path
import hashlib,json,os,socket,struct,subprocess,sys,tempfile,time
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,source_mod,prepared_cache
from test_arena_items import item_fixture
ROM=ROOT/'orig/SSA.gba'

def main():
    output=ROOT/'build/custom-arena-source';output.mkdir(exist_ok=True)
    native=ROOT/'build/native-windows/Release'
    def run(args,name,**kwargs):
        r=subprocess.run(list(map(str,args)),capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=180,**kwargs)
        (output/(name+'.log')).write_text(r.stdout+r.stderr,encoding='utf-8');print(name,r.returncode,flush=True)
        assert r.returncode==0,r.stdout+r.stderr
        return r.stdout.strip()
    run([sys.executable,'-m','unittest','discover','-s','editors/slade-ssa/tests','-p','test_arena_source.py'],'source',cwd=ROOT)
    with tempfile.TemporaryDirectory(prefix='source launch Ω ',dir=output) as tmp:
        work=Path(tmp);root=work/'folder with spaces';item_fixture(root,True)
        before={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()}
        archive=work/'saved source.gro';tool.pack(root,archive);archive_bytes=archive.read_bytes()
        entries=map_compiler.compile_arena(root,'arena:map/first',tool);compiled=work/'compiled.zip';tool.write_zip(compiled,entries)
        solo=dict(entries);solo['starts.bin']=entries['starts.bin'][:8]+struct.pack('<4H',1,1,2,12)+entries['starts.bin'][16:24]+entries['starts.bin'][144:]
        single=work/'solo.zip';tool.write_zip(single,solo)
        env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
        menus=run([native/'ssa_custom_arena_win32_check.exe',ROM,root,archive,single,work/'menu-cache','arena:map/first'],'menus',cwd=work,env=env)
        cache=work/'network-cache';sessions=[]
        def peers(name,choices,matching=True):
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            processes=[];streams=[];source_pids=[];pinned=0
            try:
                for peer,(path,source) in enumerate(choices):
                    role=['--host',str(len(choices))] if not peer else ['--join','127.0.0.1']
                    renderer=['--original-renderer'] if peer%3==0 else ['--vulkan'] if peer%3==1 else []
                    selection=['--arena-source',str(path),'--arena-id','arena:map/first','--cache-dir',str(cache)] if source else ['--arena-preview',str(path)]
                    args=[str(native/'ssa_native_game.exe'),str(ROM),*role,*selection,'--port',str(port),'--net-frames','1000','--resolution','320x240','--mute',*renderer]
                    stream=(output/f'{name}-{peer}.log').open('w',encoding='utf-8');streams.append(stream)
                    start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
                    p=subprocess.Popen(args,cwd=work,env=env,stdout=stream,stderr=subprocess.STDOUT,startupinfo=start);processes.append(p)
                    if source:source_pids.append(p.pid)
                if matching:
                    deadline=time.monotonic()+75
                    while time.monotonic()<deadline:
                        leases={json.loads(p.read_text())['pid'] for p in cache.rglob('lease-*.json')}
                        if set(source_pids)<=leases and all(p.poll() is None for p in processes):break
                        assert all(p.poll() is None for p in processes),'process ended before live lease check'
                        time.sleep(.05)
                    else:raise AssertionError('reader leases were not registered')
                    with patch.object(prepared_cache,'MAX_BYTES',0),patch.object(prepared_cache,'MAX_GENERATIONS',0):
                        result=prepared_cache.prune(cache,tool,source_mod.locked,now=time.time()+120)
                    pinned=result['pinned'];assert pinned>=1
                codes=[p.wait(timeout=150) for p in processes]
            finally:
                for p in processes:
                    if p.poll() is None:p.terminate();p.wait(timeout=10)
                for stream in streams:stream.close()
            logs=[(output/f'{name}-{i}.log').read_text(encoding='utf-8',errors='replace') for i in range(len(choices))]
            if matching:assert codes==[0]*len(choices) and all('1000 synchronized simulation ticks' in t for t in logs),(codes,logs)
            else:assert all(c!=0 for c in codes) and all('mod mismatch' in t for t in logs),(codes,logs)
            sessions.append(dict(name=name,players=len(choices),matching=matching,exit_codes=codes,protected_live_generations=pinned))
            print(name,codes,flush=True)
            return logs
        peers('folder-and-gro',[(root,True),(archive,True)])
        logs=peers('warm-mixed-four',[(root,True),(archive,True),(compiled,False),(compiled,False)])
        assert all('Mod cache: reused' in logs[i] for i in (0,1))
        changed=work/'changed';tool.unpack(archive,changed);path=changed/'definitions/map/first.map.json'
        obj=tool.read_json(path);obj['gameplay']['arenaRespawn']=13;tool.write_atomic(path,tool.dump(obj))
        peers('changed-schedule',[(root,True),(changed,True)],False)
        rejects=[]
        def reject(name,args,expected=None):
            r=subprocess.run([str(native/'ssa_native_game.exe'),str(ROM),*map(str,args),'--mute'],cwd=work,env=env,capture_output=True,text=True,encoding='utf-8',errors='replace',timeout=120)
            (output/f'reject-{name}.log').write_text(r.stdout+r.stderr,encoding='utf-8')
            assert r.returncode!=0 and 'synchronized simulation ticks' not in r.stderr
            if expected:assert expected in r.stderr,r.stderr
            rejects.append(name)
        base=['--host','1','--arena-source',root,'--arena-id','arena:map/first','--cache-dir',cache]
        reject('no-id',['--host','1','--arena-source',root])
        reject('id-without-source',['--host','1','--arena-id','arena:map/first'])
        reject('mixed-preview',base+['--arena-preview',compiled])
        reject('mixed-mod',base+['--mod',compiled])
        reject('wrong-map',['--host','1','--arena-source',root,'--arena-id','arena:map/missing','--cache-dir',cache],'no cached fallback')
        obj['gameplay']['arenaRespawn']=99;tool.write_atomic(path,tool.dump(obj))
        reject('invalid-source',['--host','1','--arena-source',changed,'--arena-id','arena:map/first','--cache-dir',cache],'no cached fallback')
        # Even a self-consistent cached hash cannot bypass independent native admission.
        prepared=source_mod.prepare(root,ROM,cache,arena_id='arena:map/first',lease_pid=os.getpid())
        payload=Path(prepared['path']);payload.write_bytes(b'invalid cached arena');meta=payload.with_name('cache.json');record=tool.read_json(meta)
        record['sha256']=hashlib.sha256(payload.read_bytes()).hexdigest();tool.write_atomic(meta,tool.dump(record))
        reject('forged-cache',base,'Custom arena preview rejected')
        assert before=={str(p.relative_to(root)):p.read_bytes() for p in root.rglob('*') if p.is_file()} and archive.read_bytes()==archive_bytes
        assert not list(work.rglob('save.dat*')) and not list(work.rglob('scores.dat'))
        files=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in files)
        report=dict(result='pass',status='entry16 partial: explicit folder/GRO arena source launch delivered',source_tests=9,menus=menus,
                    separate_process_sessions=sessions,rejections=rejects,backend_files=len(files),backend_distributions_identical=True,
                    source_files_preserved=True,no_save_files=True,
                    executable_sha256={n:hashlib.sha256((native/n).read_bytes()).hexdigest() for n in ('ssa_native_game.exe','ssa_custom_arena_win32_check.exe')},
                    limitations='Local UDP only. Explicit map selection, no linked profiles/replacement stacks, arena runtime package registration, browser arena discovery, co-op or SLADE Compile/Play Arena controls.')
        (ROOT/'analysis/custom-arena-source-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
