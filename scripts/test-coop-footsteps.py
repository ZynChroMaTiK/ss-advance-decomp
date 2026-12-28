"""Private co-op original footsteps with unchanged traversal and exact PCM."""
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
    for name in ('coop-footsteps','coop-sounds','coop-music','coop-advance','coop-exits','coop-knockback','coop-encounters','coop-melee','coop-cd','coop-blasts','coop-damage','coop-selection','coop-weapons','coop-pickups','coop-retry','coop-hazards','coop-switches','coop-movers','coop-controls','coop-motion','coop-entry','coop-admission','arena-selection','arena-package','mod-browser','multiplayer-content'):
        path=ROOT/f'analysis/{name}-validation.json';report=json.loads(path.read_text());assert report['result']=='pass'
        hashes=report['executable_sha256']
        if isinstance(hashes,str):
            hashes={str(native/'ssa_mod_browser_win32_check.exe'):hashes,str(native/'ssa_native_game.exe'):report['main_game_sha256']}
        for filename,digest in hashes.items():
            exe=Path(filename)
            if not exe.is_absolute():exe=(ROOT if len(exe.parts)>1 else native)/exe
            assert hashlib.sha256(exe.read_bytes()).hexdigest()==digest,f'Stale {name} executable: {exe}'
        if name=='coop-footsteps':
            current=report
            for filename,digest in report['source_sha256'].items():
                assert hashlib.sha256((ROOT/filename).read_bytes()).hexdigest()==digest,f'Stale co-op footsteps source: {filename}'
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
    (ROOT/'analysis/coop-footsteps-validation.json').write_text(json.dumps(current,indent=2)+'\n')
    print('PASS current co-op original footsteps and all campaign/multiplayer regression evidence')

def main():
    output=ROOT/'build/coop-footsteps';output.mkdir(exist_ok=True);native=ROOT/'build/native-windows/Release';packages=[]
    with tempfile.TemporaryDirectory(prefix='SSA team footsteps ') as tmp:
        for players,carry in [(p,c) for c in (False,True) for p in (2,4,16)]:
            root=Path(tmp)/f'source{players}-{carry}';offset=20000 if players==16 else 0
            plan=fixture(root,players,players!=2,offset)
            path=root/'definitions/campaign/main.campaign.json';obj=tool.read_json(path);obj['inventoryCarry']=carry;path.write_bytes(tool.dump(obj))
            tool.add(root,'music','level');path=root/'definitions/music/level.music.json';obj=tool.read_json(path)
            obj.update(module='music/level.xm',gain=0.5,loop='repeat');path.write_bytes(tool.dump(obj));tool.write_atomic(root/obj['module'],module())
            for name,loop in [('cue',False),('hum',True)]:
                tool.add(root,'sound',name);path=root/f'definitions/sound/{name}.sound.json';obj=tool.read_json(path)
                obj.update(sample=f'sounds/{name}.wav',loop=loop,spatial='mono',voiceLimit=2,gain=0.5)
                path.write_bytes(tool.dump(obj));tool.write_atomic(root/obj['sample'],wav())
            tool.add(root,'emitter','hum');path=root/'definitions/emitter/hum.emitter.json';obj=tool.read_json(path)
            obj.update(sound='campaign:sound/hum',radius=512,activation='level-start',loop=True);path.write_bytes(tool.dump(obj))
            for name in ('first','second'):
                path=root/f'definitions/map/{name}.map.json';obj=tool.read_json(path)
                obj['gameplay']=dict(title='Original footsteps fixture',actors=[],exit='sector')
                obj['music']={'level':'campaign:music/level'} if carry else {}
                if name=='first':
                    obj['gameplay']['events']=[dict(id='quiet',delayTicks=32),dict(id='again',delayTicks=64)]
                    obj['musicEvents']={'quiet':'','again':'campaign:music/level'}
                    obj['soundEvents']={'quiet':'campaign:sound/cue','again':'campaign:sound/cue'}
                    obj['ambientEmitters']=[dict(emitter='campaign:emitter/hum',x=offset+256,y=offset+256,z=64)]
                path.write_bytes(tool.dump(obj))
            before=sprite_editor.source_files(root);plan_file=Path(tmp)/f'plan{players}-{carry}.json';plan_file.write_bytes(tool.dump(plan))
            package=output/f'footsteps-{players}-{carry}.zip';coop_compiler.export(root,plan['campaign'],plan_file,package,tool)
            assert before==sprite_editor.source_files(root);packages.append(package)
        exe=native/'ssa_coop_footsteps_check.exe'
        r=subprocess.run([str(exe),str(ROOT/'orig/SSA.gba'),*map(str,packages)],capture_output=True,text=True,timeout=420)
        (output/'native.log').write_text(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr
        assert '44 observer/map cases, 10560 unchanged traversal/PCM comparisons' in r.stdout
        backends=[p for p in (ROOT/'editors/slade-ssa/backend').iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z')]
        for dest in (native/'mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):assert all((dest/p.name).read_bytes()==p.read_bytes() for p in backends)
        report=dict(result='pass',date='2026-11-21',status='entry17 partial: private original player footsteps; 17 of18 delivered',
            native=r.stdout.strip(),observer_cases=44,traversal_pcm_comparisons=10560,cancellations=220,player_counts=[2,4,16],sample_rates=[8000,44100,48000],
            renderers=['Original','Software','Vulkan'],source_preserved=True,backend_files=len(backends),backend_distributions_identical=True,
            source_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in (
                'src/coop_session.c','src/coop_motion.c','src/coop_internal.h','src/coop_music.inc','src/coop_sounds.inc','src/coop_footsteps.inc','include/ssa/coop_session.h',
                'src/physics.c','src/player_runtime.c','src/native_game.c','src/native_audio.inc','src/audio.c','platform/win32/game_campaign_sounds.inc',
                'tests/test_coop_music.c','tests/coop_audio_oracle.inc','tests/test_coop_sounds.c','tests/test_coop_footsteps.c','scripts/test-coop-footsteps.py')},
            executable_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (exe,native/'ssa_native_game.exe')},
            limitations='Private original ROM footstep cues only; no original replacement bank layering or other native SFX/device/worker/network/launch. PCM compared against existing camera routine, PC grounded filter and mixer; quiet traversal is an independent world. Controlled placements, no uninterrupted playthrough/listening test. Full Linux sanitizer remains blocked by existing portability errors.')
        (ROOT/'analysis/coop-footsteps-validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(r.stdout.strip());print('PASS preserved sources and identical backend distributions')
if __name__=='__main__':
    if '--audit-only' in sys.argv:audit()
    else:main()
