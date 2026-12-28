"""Real native arena catalogue selection, launch and return-path integration."""
from pathlib import Path
import hashlib,json,os,socket,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import arena_editor,map_source,ssa_tool as tool,sprite_editor
from test_arena_items import item_fixture
from test_arena_preview import fixture
from campaign_fixtures import campaign
from map_fixtures import text
from texture_fixtures import ROM

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('arena-selection','arena-package','arena-discovery','multiplayer-content','mod-browser'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='arena-selection':selection=report
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    r=subprocess.run([str(native/'ssa_menu_multiplayer_check.exe'),str(ROM)],capture_output=True,text=True,timeout=30)
    assert r.returncode==0,r.stdout+r.stderr
    selection.update(status='entry16 delivered: custom multiplayer arenas; 17 of 18 retained entries complete',
                     regression_evidence_sha256=evidence,original_menu_regression=r.stdout.strip())
    (ROOT/'analysis/arena-selection-validation.json').write_text(json.dumps(selection,indent=2)+'\n')
    print('PASS arena delivery audit: current selection, package, discovery, campaign browser and original multiplayer binaries; stock menu regression')

def main():
    output=ROOT/'build/arena-selection';output.mkdir(exist_ok=True)
    native=ROOT/'build/native-windows/Release'
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    unit=subprocess.run([str(native/'ssa_arena_selection_menu_check.exe'),str(ROM)],cwd=ROOT,capture_output=True,text=True,timeout=30)
    (output/'menu.log').write_text(unit.stdout+unit.stderr);assert unit.returncode==0,unit.stdout+unit.stderr
    with tempfile.TemporaryDirectory(dir=output,prefix='selection Ω ') as tmp:
        work=Path(tmp);host=work/'host';guest=work/'guest';host.mkdir();guest.mkdir()
        source=work/'source';item_fixture(source);before=sprite_editor.source_files(source);tool.pack(source,host/'a-arena.gro')
        good=work/'good.ssamod';arena_editor.export(source,'arena:map/first',good,tool,runtime=True)
        (guest/'arena.ssamod').write_bytes(good.read_bytes())
        with zipfile.ZipFile(good) as z:members={n:z.read(n) for n in z.namelist()}
        meta=json.loads(members['mod.json']);meta['release']='99.0.0';members['mod.json']=tool.dump(meta)
        changed=work/'changed.ssamod';tool.write_zip(changed,members)
        single=work/'single';blocks=fixture(single)
        blocks['thing']=[t for t in blocks['thing'] if t['type']!=2 or t['user_ssa_id']=='start0']
        tool.write_atomic(single/'maps/first.udmf',map_source.encode_source(text(blocks)))
        one=work/'single.ssamod';arena_editor.export(single,'arena:map/first',one,tool,runtime=True)
        with zipfile.ZipFile(one) as z:members={n:z.read(n) for n in z.namelist()}
        meta=json.loads(members['mod.json']);meta.update(id='solo',title='Solo arena');members['mod.json']=tool.dump(meta)
        tool.write_zip(host/'b-single.ssamod',members)
        camp=work/'campaign';campaign(camp);tool.pack(camp,host/'c-campaign.gro')
        installed={p.name:p.read_bytes() for p in host.iterdir()}
        sentinels={work/f'selection-{kind}-{i}.dat':f'preserve {kind} {i}'.encode() for kind in ('profile','multiplayer') for i in range(2)}
        for p,data in sentinels.items():p.write_bytes(data)
        exe=native/'ssa_arena_selection_win32_check.exe'
        env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
            sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        r=subprocess.run([str(exe),str(ROM),str(host),str(guest),str(good),str(changed),str(port)],cwd=work,env=env,startupinfo=startup,capture_output=True,text=True,timeout=240)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        assert all(p.read_bytes()==data for p,data in sentinels.items())
        assert installed=={p.name:p.read_bytes() for p in host.iterdir()}
        assert before==sprite_editor.source_files(source)==sprite_editor.source_files(host/'a-arena.gro')
        assert not list(work.rglob('scores.dat'))
        for name in ('arena-multiplayer.bmp','arena-selection.bmp'):(output/name).write_bytes((work/name).read_bytes())
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):
            assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-08',status='entry16 arena selection/launch implemented; completion subject to regression audit',
                    menu=unit.stdout.strip(),native=r.stdout.strip(),network_matches=2,active_ticks_per_match=180,
                    renderers=['Original','Vulkan'],source_and_installed_host_files_preserved=True,
                    profile_and_multiplayer_sentinels_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
                    executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,native/'ssa_arena_selection_menu_check.exe',native/'ssa_native_game.exe')},
                    limitations='Hidden local UDP integration, not a manual LAN/Internet playthrough. Arena-only source discovery and single-arena runtime packages; no co-op, live arena reload, saves or showcase.')
        (ROOT/'analysis/arena-selection-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(unit.stdout.strip());print(r.stdout.strip());print('PASS preserved sources, installed host packs, profiles and multiplayer preferences')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
