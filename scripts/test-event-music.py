"""Synthetic campaign event music, native rejection and threaded frontend."""
from pathlib import Path
import json, os, struct, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool, campaign_compiler, runtime_mod
from test_event_music import event_campaign
from texture_fixtures import ROM

def main():
    with tempfile.TemporaryDirectory(prefix='event-xm-',dir=ROOT/'build') as temporary:
        work=Path(temporary);root=work/'source';identity=event_campaign(root)
        entries=campaign_compiler.compile_campaign(root,identity,tool)
        def pack(name,content,missing=None):
            pkg=runtime_mod.package(content,'campaign','campaign','0.1.0','Event music',tool)
            if missing:
                obj=json.loads(pkg['mod.json']);obj['requiredCapabilities'].remove(missing);pkg['mod.json']=tool.dump(obj)
            path=work/(name+'.ssamod');tool.write_zip(path,pkg);return path
        good=pack('valid',entries);bad=[]
        for name,offset,value in [('maps',8,3),('tracks',10,65),('bindings',12,0),('reserved',14,1),('initial',16,2),
                                  ('initial-reserved',18,1),('map',24,2),('event',26,3),('slot',28,2),('cue-reserved',30,1),
                                  ('duplicate',34,0),('unused-track',28,0)]:
            edited=dict(entries);blob=bytearray(edited['music.bin']);struct.pack_into('<H',blob,offset,value)
            edited['music.bin']=bytes(blob);bad.append(pack(name,edited))
        for name,offset,value in [('payload-offset',48,0),('gain',56,262145),('loop',60,2),('module',80,0)]:
            edited=dict(entries);blob=bytearray(edited['music.bin']);struct.pack_into('<I',blob,offset,value);edited['music.bin']=bytes(blob);bad.append(pack(name,edited))
        bad.append(pack('missing-cap',entries,'event-music-v1'))
        edited=dict(entries);edited['music.bin']+=b'x';bad.append(pack('trailing',edited))
        # Compile a separate source at both native count limits; never mutate the normal playback fixture.
        import shutil
        maximum=work/'maximum';shutil.copytree(root,maximum);manifest=tool.manifest(maximum)
        obj=tool.read_json(maximum/'definitions/map/first.map.json');track=tool.read_json(maximum/'definitions/music/level.music.json')
        obj['gameplay']={'events':[{'id':f'event-{i}','delayTicks':i} for i in range(64)]};obj['musicEvents']={}
        for i in range(64):
            mid=f'campaign:music/track-{i}';rel=f'definitions/music/track-{i}.music.json';manifest['assets'][mid]=rel
            tool.write_atomic(maximum/rel,tool.dump(dict(track,id=mid)));obj['musicEvents'][f'event-{i}']=mid
        obj['music']={'level':'campaign:music/track-0'};tool.write_atomic(maximum/'definitions/map/first.map.json',tool.dump(obj));tool.write_atomic(maximum/'mod.json',tool.dump(manifest))
        full=pack('maximum',campaign_compiler.compile_campaign(maximum,identity,tool))
        exe=ROOT/'build/native-windows/Release'
        result=subprocess.run([str(exe/'ssa_event_music_check.exe'),str(ROM),str(good),str(full),*map(str,bad)],capture_output=True,text=True,timeout=90)
        print(result.stdout+result.stderr);assert result.returncode==0
        mods=work/'mods';mods.mkdir();tool.pack(root,mods/'events.gro')
        result=subprocess.run([str(exe/'ssa_graphics_frontend_win32_check.exe'),str(ROM),str(mods),str(work/'profile.bin'),'event-music'],cwd=ROOT,
                              env=dict(os.environ,SSA_PYTHON=sys.executable),capture_output=True,text=True,timeout=180)
        print(result.stdout+result.stderr);assert result.returncode==0
        report={'date':'2026-11-05','result':'pass','malformed_packages':len(bad),'maximum_64_tracks_and_events':True,'native':'actual event ticks, one-shot selection, priority, pause, completion and retry',
                'threaded_frontend':'predecoded event tracks, playback, silence, resume, pause, retry and release','installed_mods_changed':False}
        (ROOT/'analysis/event-music-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
