"""Exact multiplayer replacement-pack agreement and native frontend delivery gate."""
from pathlib import Path
import hashlib,json,os,runpy,socket,subprocess,sys,tempfile,time,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,base_graphics,original_music,runtime_mod,campaign_compiler,source_mod
from test_original_music import soundtrack
from test_sounds import wav
from texture_fixtures import ROM
from png_profile import encode

def run(command,log,**kw):
    r=subprocess.run(list(map(str,command)),capture_output=True,text=True,timeout=180,**kw)
    output=r.stdout+r.stderr;log.write_text(output);print(output);assert r.returncode==0,(r.returncode,output)
    return output

def wait_for_host(process,port,startup):
    # Source preparation precedes socket creation. Observe the owning PID rather
    # than spending the compiled guest's connection timeout on that preparation.
    # netstat is read-only: probing with bind() could steal the host's chosen port.
    started=time.monotonic();deadline=started+100
    while time.monotonic()<deadline:
        assert process.poll() is None,'Host exited before opening its UDP socket'
        result=subprocess.run(['netstat','-ano','-p','udp'],capture_output=True,text=True,timeout=10,startupinfo=startup)
        assert result.returncode==0,result.stderr
        for line in result.stdout.splitlines():
            fields=line.split()
            if len(fields)>=4 and fields[0]=='UDP' and fields[1].rsplit(':',1)[-1]==str(port) and fields[-1]==str(process.pid):
                return round(time.monotonic()-started,3)
        time.sleep(0.1)
    raise AssertionError('Host did not open its UDP socket within 100 seconds')

def main():
    output=ROOT/'build/multiplayer-content';output.mkdir(exist_ok=True)
    native=ROOT/'build/native-windows/Release'
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        work=Path(temporary);root=work/'source';cid=soundtrack(root);m=tool.manifest(root)
        music_id=next(iter(m['soundtrack'].values()));obj=tool.read_json(root/m['assets'][music_id])
        tool.write_atomic(root/obj['module'],runpy.run_path(str(ROOT/'editors/slade-ssa/examples/modding-showcase/create.py'))['music']())
        m['soundtrack']={f'music/{i}':music_id for i in range(110,134)};tool.save_manifest(root,m)
        tool.add(root,'sound','shot');m=tool.manifest(root);sid=m['id']+':sound/shot'
        obj=tool.read_json(root/m['assets'][sid]);obj.update(sample='sounds/shot.wav',loop=False,spatial='mono')
        tool.write_atomic(root/obj['sample'],wav());tool.write_atomic(root/m['assets'][sid],tool.dump(obj))
        m['sounds']={'sound/007':sid};tool.save_manifest(root,m)
        rom=ROM.read_bytes();base_graphics.declare_palettes(root,rom,tool);assets=base_graphics.catalog(rom);m=tool.manifest(root)
        m['graphics']={}
        for key in ['wall/egypt/000/0','wall/rome/000/0','actor/121/0001']:
            art=assets[key];path='replacements/'+key.replace('/','-')+'.png';pixels=bytes(len(art['pixels'])) if key.startswith('actor') else bytes([12])*len(art['pixels'])
            tool.write_atomic(root/path,encode(art['width'],art['height'],pixels,art['palette'],art.get('masked',False)));m['graphics'][key]=path
        tool.save_manifest(root,m)
        entries=original_music.compile_replacements(root,ROM,tool)
        package=runtime_mod.package(entries,'graphics',m['id'],m['release'],m['title'],tool)
        good=output/'good.ssamod';tool.write_zip(good,package)
        repacked=output/'repacked.ssamod'
        with zipfile.ZipFile(repacked,'w',compression=zipfile.ZIP_STORED) as z:
            for name in reversed(list(package)):
                info=zipfile.ZipInfo(name,(2024,2,3,4,5,6));info.external_attr=0o100644<<16;z.writestr(info,package[name])
        assert good.read_bytes()!=repacked.read_bytes()
        different=output/'different.ssamod';changed=runtime_mod.package(entries,'graphics',m['id'],'0.1.1',m['title'],tool);tool.write_zip(different,changed)
        sound_changed=output/'sound-changed.ssamod';sfx=dict(entries);blob=bytearray(sfx['original-sounds.bin']);blob[-1]^=1;sfx['original-sounds.bin']=bytes(blob)
        tool.write_zip(sound_changed,runtime_mod.package(sfx,'graphics',m['id'],m['release'],m['title'],tool))
        audio_only=output/'audio-only.ssamod';tool.write_zip(audio_only,runtime_mod.package({k:v for k,v in entries.items() if k!='graphics.bin'},'graphics',m['id'],m['release'],m['title'],tool))
        campaign=output/'campaign.ssamod';tool.write_zip(campaign,runtime_mod.package(campaign_compiler.compile_campaign(root,cid,tool),'campaign',m['id'],m['release'],m['title'],tool))
        network=run([native/'ssa_multiplayer_content_check.exe'],output/'network.log')
        consumer=run([native/'ssa_multiplayer_content_win32_check.exe',ROM,good,repacked,sound_changed,audio_only,campaign],output/'consumer.log')
        packed=work/'replacements.gro';tool.pack(root,packed)
        env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
        sessions=[]
        def peers(name,arena,paths,matching=True):
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
            processes=[];streams=[];host_ready_seconds=None
            try:
                for peer,path in enumerate(paths):
                    role=['--host','2','--arena',str(arena)] if not peer else ['--join','127.0.0.1']
                    renderer=['--original-renderer'] if not peer else ['--vulkan']
                    command=[str(native/'ssa_native_game.exe'),str(ROM),*role,'--arena-mod',str(path),'--port',str(port),'--name',f'Matched{peer}','--net-frames','180','--resolution','320x240','--mute',*renderer]
                    stream=(output/f'{name}-{peer}.log').open('w');streams.append(stream)
                    start=subprocess.STARTUPINFO();start.dwFlags|=subprocess.STARTF_USESHOWWINDOW;start.wShowWindow=0
                    processes.append(subprocess.Popen(command,cwd=work,env=env,stdout=stream,stderr=subprocess.STDOUT,startupinfo=start))
                    if not peer:host_ready_seconds=wait_for_host(processes[0],port,start)
                codes=[p.wait(timeout=100) for p in processes]
            finally:
                for p in processes:
                    if p.poll() is None:p.terminate();p.wait(timeout=10)
                for stream in streams:stream.close()
            logs=[(output/f'{name}-{p}.log').read_text() for p in range(2)]
            if matching:assert codes==[0,0] and all('180 synchronized simulation ticks' in log for log in logs),(codes,logs)
            else:assert any(code!=0 for code in codes) and any('mod mismatch' in log for log in logs) and all('synchronized simulation ticks' not in log for log in logs),(codes,logs)
            sessions.append({'name':name,'arena':arena,'matching':matching,'exit_codes':codes,'host_ready_seconds':host_ready_seconds,'logs':[f'build/multiplayer-content/{name}-{p}.log' for p in range(2)]})
            print('PASS processes',name,codes,flush=True)
        peers('source-and-runtime',0,[root,repacked])
        peers('gro-and-runtime',3,[packed,repacked])
        peers('different-release',0,[good,different],False)
        peers('different-pcm',0,[good,sound_changed],False)
        # Explicitly unsupported content is rejected before opening a socket.
        rejected=subprocess.run([str(native/'ssa_native_game.exe'),str(ROM),'--host','1','--arena-mod',str(campaign),'--net-frames','180','--mute'],cwd=work,env=env,capture_output=True,text=True,timeout=30)
        assert rejected.returncode!=0 and 'requires an original' in rejected.stderr
        backend=ROOT/'editors/slade-ssa/backend';files=[p for p in backend.iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dist in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dist/p.name).read_bytes()==p.read_bytes() for p in files)
        report=dict(result='pass',scope='strict opt-in original-arena replacement packs; custom arenas/co-op remain pending',
                    network=network.strip(),consumer=consumer.strip(),separate_process_sessions=sessions,
                    campaign_rejected=True,backend_files=len(files),backend_distributions_identical=True,
                    executable_sha256={n:hashlib.sha256((native/n).read_bytes()).hexdigest() for n in ('ssa_native_game.exe','ssa_multiplayer_content_check.exe','ssa_multiplayer_content_win32_check.exe')},
                    limitations='Local UDP tests, not a physical LAN/Internet test or authentication. No download, arbitrary mod stack, custom arenas or co-op.')
        (ROOT/'analysis/multiplayer-content-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
