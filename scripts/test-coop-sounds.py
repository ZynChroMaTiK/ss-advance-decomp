"""Private co-op authored sounds with actual single-player sound policy PCM parity."""
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import coop_compiler,ssa_tool as tool,sprite_editor
from test_coop_compiler import fixture
from test_xm import module
from test_sounds import wav

def audit():
    native=ROOT/'build/native-windows/Release';evidence={}
    for name in ('coop-sounds','coop-music','coop-advance','coop-exits','coop-knockback','coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-sounds':
            current=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale co-op sounds source: {filename}'
        else:evidence[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    for name in ('control-editor','encounter-editor','event-music','sounds'):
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
    (ROOT/'analysis/coop-sounds-validation.json').write_text(json.dumps(current,indent=2)+'\n')
    print('PASS current co-op campaign sounds and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-sounds';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team sounds ') as tmp:
        for players,carry,maximum in [(p,c,False) for c in (False,True) for p in (2,4,16)]+[(2,True,True)]:
            root=Path(tmp)/f'source{players}-{carry}-{maximum}';offset=20000 if players==16 else 0
            plan=fixture(root,players,players!=2,offset)
            path=root/'definitions/campaign/main.campaign.json';obj=tool.read_json(path);obj['inventoryCarry']=carry;path.write_bytes(tool.dump(obj))
            tool.add(root,'music','level');path=root/'definitions/music/level.music.json';obj=tool.read_json(path)
            obj.update(module='music/level.xm',gain=0.5,loop='repeat');path.write_bytes(tool.dump(obj));tool.write_atomic(root/obj['module'],module())
            names=[f'cue-{i:02}' for i in range(63)] if maximum else ['shot','local']
            for name in names+['hum']:
                tool.add(root,'sound',name);path=root/f'definitions/sound/{name}.sound.json';obj=tool.read_json(path)
                obj.update(sample=f'sounds/{name}.wav',loop=name=='hum',spatial='none' if name=='local' else 'mono',voiceLimit=2,gain=0.5)
                path.write_bytes(tool.dump(obj));tool.write_atomic(root/obj['sample'],wav(2 if name=='local' else 1))
            for name,sound in [('loop','hum'),('once',names[0])]:
                tool.add(root,'emitter',name);path=root/f'definitions/emitter/{name}.emitter.json';obj=tool.read_json(path)
                obj.update(sound='campaign:sound/'+sound,radius=512,activation='event',loop=name=='loop');path.write_bytes(tool.dump(obj))
            for name in ('first','second'):
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path);obj['gameplay']=dict(title='Team sounds fixture',actors=[],exit='sector')
                obj['music']={'level':'campaign:music/level'} if carry else {}
                if name=='first':
                    if maximum:
                        obj['gameplay']['events']=[dict(id=f'e-{i:02}',delayTicks=2) for i in range(64)]
                        obj['soundEvents']={f'e-{i:02}':'campaign:sound/'+names[i%63] for i in range(64)}
                        obj['musicEvents']={'e-00':'','e-63':'campaign:music/level'}
                        obj['ambientEmitters']=[dict(emitter='campaign:emitter/loop',x=offset+256,y=offset+256,z=64,afterEvent='e-00') for _ in range(16)]
                    else:
                        obj['gameplay']['events']=[dict(id='start',bounds=[offset+800,offset+800,offset+950,offset+950],delayTicks=2),
                            dict(id='local',afterEvents=['start'],delayTicks=4),dict(id='stop',afterEvents=['start'],delayTicks=22),
                            dict(id='late',afterEvents=['stop'],delayTicks=2),dict(id='same',afterEvents=['late'],delayTicks=2)]
                        obj['soundEvents']={'start':'campaign:sound/shot','local':'campaign:sound/local','late':'campaign:sound/shot','same':'campaign:sound/shot'}
                        obj['musicEvents']={'local':'','late':'campaign:music/level','same':'campaign:music/level'}
                        def emitter(kind,**kw):return dict(emitter='campaign:emitter/'+kind,x=offset+256,y=offset+256,z=64,**kw)
                        obj['ambientEmitters']=[emitter('loop',afterEvent='start',stopEvent='stop'),emitter('once',afterEvent='start'),
                            emitter('loop',afterEvent='local'),emitter('once',afterEvent='start',stopEvent='start'),
                            emitter('loop',afterEvent='late',stopEvent='late')]
                path.write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=Path(tmp)/f'plan{players}-{carry}-{maximum}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'sounds-{players}-{carry}-{maximum}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_sounds_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],capture_output=True,text=True,timeout=420)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        assert '46 observer/map cases, 3680 frontend-policy PCM comparisons' in r.stdout
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: private authored sound events and emitters; 17 of18 delivered',
            native=r.stdout.strip(),observer_cases=46,frontend_policy_pcm_comparisons=3680,cancellations=230,late_attachments=7,player_counts=[2,4,16],sample_rates=[8000,44100,48000],
            maximum_custom_sounds=64,maximum_events=64,maximum_emitters=16,concurrent_event_music=True,renderers=['Original','Software','Vulkan'],
            source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_session.c','src/coop_music.inc','src/coop_sounds.inc','include/ssa/coop_session.h',
                'src/audio.c','platform/win32/game_campaign_sounds.inc','tests/test_coop_music.c','tests/coop_audio_oracle.inc','tests/test_coop_sounds.c','scripts/test-coop-sounds.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in
                (exe,native/'ssa_native_game.exe',native/'ssa_graphics_frontend_win32_check.exe')},
            limitations='Private synchronous PCM only. Actual frontend sound policy runs against a projected observer snapshot, not an uninterrupted single-player/team playthrough. Controlled placement and void-floor hazards. No native gameplay SFX, device/worker, listening test, network or launch integration. Full Linux sanitizer build remains blocked by existing portability errors.')
        (ROOT/'analysis/coop-sounds-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources and identical backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
