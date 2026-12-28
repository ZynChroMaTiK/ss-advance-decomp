"""Synthetic PCM banks, strict native admission and threaded frontend lifecycle."""
from pathlib import Path
import json,os,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,original_music,campaign_compiler,package_resolver,runtime_mod,sound_compiler
from test_sounds import sounds
from texture_fixtures import ROM

def main():
    with tempfile.TemporaryDirectory(prefix='sounds-',dir=ROOT/'build') as temporary:
        work=Path(temporary);root=work/'source';identity=sounds(root);manifest=tool.manifest(root)
        original=original_music.compile_replacements(root,ROM,tool)
        campaign=campaign_compiler.compile_campaign(root,identity,tool)
        def pack(name,entries,kind='campaign',missing=None):
            pkg=runtime_mod.package(entries,kind,'campaign','0.1.0','Sounds',tool)
            if missing:
                meta=json.loads(pkg['mod.json']);meta['requiredCapabilities'].remove(missing);pkg['mod.json']=tool.dump(meta)
            path=work/(name+'.ssamod');tool.write_zip(path,pkg);return path
        first=pack('original',original,'graphics');good=pack('campaign',campaign);bad=[]
        for name,offset,value in [('magic',0,0),('count',8,111),('reserved',12,1),('key',16,110),('offset',20,0),('bytes',24,0),('rate',28,96000),('frames',32,0),('gain',36,262145),('loop',40,2),('stereo',40,5),('unknown-flags',40,8)]:
            entries=dict(original);blob=bytearray(entries['original-sounds.bin']);struct.pack_into('<I',blob,offset,value);entries['original-sounds.bin']=bytes(blob);bad.append(pack(name,entries,'graphics'))
        for name,offset,value in [('priority',44,256),('voices',46,33),('zero-voices',46,0)]:
            entries=dict(original);blob=bytearray(entries['original-sounds.bin']);struct.pack_into('<H',blob,offset,value);entries['original-sounds.bin']=bytes(blob);bad.append(pack(name,entries,'graphics'))
        bad.append(pack('missing-original-cap',original,'graphics','original-sounds-v1'))
        for name,offset,value in [('maps',8,3),('cues',10,129),('emitters',12,33),('reserved',14,1),('cue-map',16,2),('cue-event',18,3),('cue-sound',20,64),('cue-reserved',22,1),('cue-duplicate',26,0),('emitter-map',32,2),('emitter-sound',34,1),('emitter-x',36,65535),('emitter-z',40,192),('radius',42,0),('start',44,3),('stop',46,3),('loop',48,0),('emitter-reserved',50,1),('emitter-reserved2',52,1),('emitter-reserved3',54,1)]:
            entries=dict(campaign);blob=bytearray(entries['sounds.bin']);struct.pack_into('<H',blob,offset,value);entries['sounds.bin']=bytes(blob);bad.append(pack('campaign-'+name,entries))
        for cap in ('campaign-sounds-v1','ambient-emitters-v1'):bad.append(pack('missing-'+cap,campaign,missing=cap))
        entries=dict(campaign);entries['sounds.bin']+=b'x';bad.append(pack('trailing',entries))
        mods=work/'mods';mods.mkdir();tool.pack(root,mods/'a.gro')
        other=work/'quiet';tool.init(other,'quiet');tool.add(other,'sound','shot');m=tool.manifest(other)
        sample=tool.read_json(root/'definitions/sound/shot.sound.json');sample.update(id='quiet:sound/shot',gain=0.5)
        tool.write_atomic(other/m['assets'][sample['id']],tool.dump(sample));tool.write_atomic(other/sample['sample'],(root/sample['sample']).read_bytes())
        m['sounds']={'sound/007':sample['id']};tool.write_atomic(other/'mod.json',tool.dump(m));tool.pack(other,mods/'b.gro')
        del manifest['sounds'];tool.write_atomic(root/'mod.json',tool.dump(manifest))
        profile=work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':['source'],'campaign':identity,'overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool);linked=pack('linked',linked)
        # Exercise every custom slot, event slot, emitter slot and original target together.
        import shutil,copy
        maximum=work/'maximum';shutil.copytree(root,maximum);m=tool.manifest(maximum)
        obj=tool.read_json(maximum/'definitions/map/first.map.json');sample=tool.read_json(maximum/'definitions/sound/shot.sound.json')
        obj['gameplay']={'events':[{'id':f'e-{i}','delayTicks':i} for i in range(64)]};obj['soundEvents']={}
        for i in range(63):
            sid=f'campaign:sound/s-{i}';rel=f'definitions/sound/s-{i}.sound.json';m['assets'][sid]=rel
            tool.write_atomic(maximum/rel,tool.dump(dict(sample,id=sid)));obj['soundEvents'][f'e-{i}']=sid
        obj['soundEvents']['e-63']='campaign:sound/s-0'
        emitter=copy.deepcopy(obj['ambientEmitters'][0]);emitter.update(afterEvent='e-0',stopEvent='e-63');obj['ambientEmitters']=[emitter]*16
        m['sounds']={f'sound/{i:03}':'campaign:sound/shot' for i in range(110)}
        tool.write_atomic(maximum/'mod.json',tool.dump(m));tool.write_atomic(maximum/'definitions/map/first.map.json',tool.dump(obj))
        full=campaign_compiler.compile_campaign(maximum,identity,tool);full['original-sounds.bin']=sound_compiler.original(maximum,tool);full=pack('maximum',full)
        exe=ROOT/'build/native-windows/Release'
        result=subprocess.run([str(exe/'ssa_sounds_check.exe'),str(ROM),str(first),str(good),str(linked),str(full),*map(str,bad)],capture_output=True,text=True,timeout=90)
        print(result.stdout+result.stderr);assert result.returncode==0
        # All eight preview flag combinations, including linked resolution ordering.
        from test_xm import module
        from png_profile import encode
        tool.add(root,'music','level');path=root/'definitions/music/level.music.json';obj=tool.read_json(path);obj['module']='music/level.xm'
        tool.write_atomic(path,tool.dump(obj));tool.write_atomic(root/obj['module'],module())
        tool.add(root,'cutscene','intro');path=root/'definitions/cutscene/intro.cutscene.json';obj=tool.read_json(path)
        palette_id=tool.manifest(root)['editor']['palette'];palette=tool.read_json(root/tool.manifest(root)['assets'][palette_id])['colors']
        obj.update(palette=palette_id,panels=[{'image':'images/intro.png','text':'Sound profile test','durationMs':1000}])
        tool.write_atomic(path,tool.dump(obj));tool.write_atomic(root/'images/intro.png',encode(128,128,bytes(128*128),palette,False))
        cp=root/'definitions/campaign/main.campaign.json';mp=root/'definitions/map/first.map.json'
        for music in (False,True):
            for panels in (False,True):
                c=tool.read_json(cp);c['chapters']=[{'event':'intro','cutscene':'campaign:cutscene/intro'}] if panels else [];tool.write_atomic(cp,tool.dump(c))
                m=tool.read_json(mp);m['music']={'level':'campaign:music/level'} if music else {};tool.write_atomic(mp,tool.dump(m))
                for linked_profile in (False,True):
                    entries=package_resolver.build(profile,tool)[0] if linked_profile else campaign_compiler.compile_campaign(root,identity,tool)
                    version=9+int(linked_profile)+2*music+4*panels;assert json.loads(entries['campaign.json'])['version']==version
                    path=pack('profile-'+str(version),entries)
                    result=subprocess.run([str(exe/'ssa_sounds_check.exe'),str(ROM),'--admit',str(path)],capture_output=True,text=True,timeout=60)
                    assert result.returncode==0,result.stdout+result.stderr
        result=subprocess.run([str(exe/'ssa_graphics_frontend_win32_check.exe'),str(ROM),str(mods),str(work/'profile.bin'),'sounds'],cwd=ROOT,env=dict(os.environ,SSA_PYTHON=sys.executable),capture_output=True,text=True,timeout=180)
        print(result.stdout+result.stderr);assert result.returncode==0
        (ROOT/'analysis/sounds-validation.json').write_text(json.dumps({'date':'2026-11-05','result':'pass','malformed_packages':len(bad),'preview_versions':list(range(9,17)),'cancellation_at_every_admission_checkpoint':True,'maximum_original_targets':110,'maximum_custom_sounds':64,'maximum_event_bindings_per_map':64,'maximum_emitters_per_map':16,'native':'owned PCM, exact mono/stereo samples, fallback, source loops, retirement, voice caps, volume, pause, falloff and cleanup; pause-menu requests and nonrestarting capped loops','threaded_frontend':'original layers/order/toggles, event dispatch, emitter start/stop and out-of-range retirement, pause, retry, return and arena isolation','installed_mods_changed':False},indent=2)+'\n')
if __name__=='__main__':main()
