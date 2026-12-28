"""Private co-op XM transport with real team events and single-player PCM parity."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor
from test_coop_compiler import fixture
from test_xm import module

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-music','coop-advance','coop-exits','coop-knockback','coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-music':
            current=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale music source: {filename}'
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor','event-music'):
        path=ROOT/f'analysis/{name}-validation.json';assert json.loads(path.read_text())['result']=='pass'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    path=ROOT/'analysis/native-combat-runtime-validation.json';legacy=json.loads(path.read_text())
    assert legacy['maps']==16 and legacy['assertions']>=26435
    for name,digest in legacy['source_sha256'].items():
        assert hashlib.sha256((ROOT/'src'/name).read_bytes()).hexdigest()==digest,f'Stale sanitizer source: {name}'
    evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('native-pickup-runtime','native-enemy-ranged','native-player-runtime','native-enemy-control-runtime'):
        path=ROOT/f'analysis/{name}-validation.json';legacy=json.loads(path.read_text())
        for filename,digest in legacy['source_sha256'].items():
            source=ROOT/filename if '/' in filename else ROOT/'src'/filename
            assert hashlib.sha256(source.read_bytes()).hexdigest()==digest,f'Stale {name} source: {filename}'
        if name=='native-pickup-runtime':
            assert legacy['maps']==16 and legacy['asan_ubsan_assertions']>=10015
            for filename,digest in legacy['fixture_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale pickup fixture: {filename}'
        evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    current['regression_evidence_sha256']=evidence
    (ROOT/'analysis/coop-music-validation.json').write_text(json.dumps(current,indent=2)+'\n')
    print('PASS current co-op campaign music and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-music';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team music ') as tmp:
        work=Path(tmp)
        for players,carry,maximum in [(p,c,False) for c in (False,True) for p in (2,4,16)]+[(2,True,True)]:
            root=work/f'source{players}-{carry}-{maximum}';offset=20000 if players==16 else 0
            plan=fixture(root,players,players!=2,offset)
            path=root/'definitions/campaign/main.campaign.json';obj=tool.read_json(path);obj['inventoryCarry']=carry;path.write_bytes(tool.dump(obj))
            names=[f'track-{i:02}' for i in range(64)] if maximum else ['level','battle']
            for i,name in enumerate(names):
                tool.add(root,'music',name);path=root/f'definitions/music/{name}.music.json';obj=tool.read_json(path)
                obj.update(module=f'music/{name}.xm',gain=1 if i==0 else 0.5,loop='repeat' if carry else 'finish')
                tool.write_atomic(root/obj['module'],bytes(module()));path.write_bytes(tool.dump(obj))
            bounds=[offset+800,offset+800,offset+950,offset+950]
            for name in ('first','second'):
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path);obj['gameplay']=dict(title='Team music fixture',actors=[],exit='sector')
                obj['music']={'level':'campaign:music/'+names[0]} if name=='first' or not carry else {}
                if name=='first':
                    if maximum:
                        obj['gameplay']['events']=[dict(id=f'cue-{i:02}',bounds=bounds) for i in range(64)]
                        obj['musicEvents']={f'cue-{i:02}':'campaign:music/'+names[i] for i in range(64)}
                    else:
                        obj['gameplay']['events']=[dict(id='late',afterEvents=['quiet'],delayTicks=3),
                            dict(id='battle',bounds=bounds,delayTicks=2),dict(id='quiet',afterEvents=['battle'],delayTicks=3),
                            dict(id='same',afterEvents=['late'],delayTicks=3),dict(id='priority-low',afterEvents=['same'],delayTicks=3),
                            dict(id='priority-high',afterEvents=['same'],delayTicks=3)]
                        obj['musicEvents']={'late':'campaign:music/level','battle':'campaign:music/battle','quiet':'',
                            'same':'campaign:music/level','priority-low':'campaign:music/level','priority-high':'campaign:music/battle'}
                path.write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=work/f'plan{players}-{carry}-{maximum}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'music-{players}-{carry}-{maximum}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_music_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],cwd=work,capture_output=True,text=True,timeout=420)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        assert '46 observer/map cases, 3680 single-player event/PCM comparison steps, 222 cue changes, 322 cancellations, 7 late attach/restart cases' in r.stdout
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: optional private synchronous XM music; 17 of18 delivered',
            native=r.stdout.strip(),observer_cases=46,single_player_pcm_steps=3680,cue_changes=222,cancellations=322,late_attach_restart_cases=7,
            player_counts=[2,4,16],sample_rates=[8000,44100,48000],maximum_event_tracks=64,loop_modes=[False,True],inventory_policies=['reset','carry'],
            renderers=['Original','Software','Vulkan'],source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_session.c','src/coop_music.inc','include/ssa/coop_session.h','src/campaign_music.inc',
                'src/audio.c','src/audio/xm.c','tests/test_coop_music.c','tests/coop_audio_oracle.inc','scripts/test-coop-music.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_event_music_check.exe',native/'ssa_graphics_frontend_win32_check.exe')},
            limitations='Private single-threaded PCM pull API, no audio device/worker, SFX, ambient emitters, networking or launch integration. Controlled player placement/void-floor/ROM faults, not a full uninterrupted campaign. Music output is compared digitally, not a human listening test. Other original enemies/fire/projectiles/team damage/individual lifecycle remain.')
        (ROOT/'analysis/coop-music-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources and identical backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
