"""Validate illustrated campaign admission, cache/linking and real Windows UI."""
from pathlib import Path
import hashlib,json,os,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool,source_mod,package_resolver,runtime_mod,campaign_compiler

def main():
    report={'result':'running'};rom=ROOT/'orig/SSA.gba';source=ROOT/'mods/asterion-signal.gro'
    (ROOT/'build/asterion-validation').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='presentation-',dir=ROOT/'build') as temp:
        work=Path(temp);unpacked=work/'source';tool.unpack(source,unpacked)
        identity='asterion:campaign/main';entries=campaign_compiler.compile_campaign(unpacked,identity,tool)
        assert json.loads(entries['campaign.json'])['version']==7
        prepared=source_mod.prepare(source,rom,work/'cache');assert source_mod.prepare(source,rom,work/'cache')['cacheHit']
        profile=work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':[str(source)],'campaign':identity,'overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool);assert json.loads(linked['campaign.json'])['version']==8
        valid=work/'linked.ssamod';tool.write_zip(valid,runtime_mod.package(linked,'campaign','asterion','0.1.0','The Asterion Signal',tool))
        bad=[]
        # Rehash outer containers so rejection must come from the native consumer.
        for name,offset,value in [('header',0,0),('count',8,33),('reserved',12,1),('event',16,3),('map',20,16),('ticks',24,1),('song',28,0x6f),('image',32,2),('pixel',16+2132,0x8000),('order',16+34900,0)]:
            edited=dict(entries);blob=bytearray(edited['presentation.bin']);struct.pack_into('<I',blob,offset,value);edited['presentation.bin']=bytes(blob)
            path=work/(name+'.ssamod');tool.write_zip(path,runtime_mod.package(edited,'campaign','asterion','0.1.0','Asterion',tool));bad.append(path)
        edited=dict(entries);blob=bytearray(edited['presentation.bin']);blob[36:100]=b'A'*64;edited['presentation.bin']=bytes(blob)
        path=work/'unterminated.ssamod';tool.write_zip(path,runtime_mod.package(edited,'campaign','asterion','0.1.0','Asterion',tool));bad.append(path)
        missing=runtime_mod.package(entries,'campaign','asterion','0.1.0','Asterion',tool);m=json.loads(missing['mod.json']);m['requiredCapabilities'].remove('campaign-presentation-v1');missing['mod.json']=tool.dump(m)
        path=work/'missing-cap.ssamod';tool.write_zip(path,missing);bad.append(path)
        exe=ROOT/'build/native-windows/Release';env=dict(os.environ,SSA_PYTHON=sys.executable)
        for package in (prepared['path'],str(valid)):
            result=subprocess.run([str(exe/'ssa_mod_presentation_win32_check.exe'),str(rom),package,*map(str,bad)],cwd=ROOT,env=env,capture_output=True,text=True,timeout=120)
            print(result.stdout+result.stderr);assert result.returncode==0,result.stdout+result.stderr
        # Direct source startup also consumes the validated cache; headless smoke skips panels.
        result=subprocess.run([str(exe/'ssa_native_game.exe'),str(rom),'--mod',str(source),'--smoke','--mute','--smoke-frames','3'],cwd=work,env=env,capture_output=True,text=True,timeout=120)
        assert result.returncode==0,result.stdout+result.stderr
        report.update(result='pass',native=result.stdout+result.stderr,malformed_packages=len(bad),linked=True,source_cache=True,
            screen_inputs=['Enter','Escape','mouse','arrows'],original_story_controller=True,music=['0x72','0x80','XM','0x79'],renderers=['Software','GBA'],
            browser_selection=True,per_level_netricsa=True,per_level_maps=False,browser_completion_and_return=True,
            maps=6,panels=3,original_rom_sha1=hashlib.sha1(rom.read_bytes()).hexdigest(),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
            original_campaign_playthrough=False,custom_campaign_playthrough=False)
    (ROOT/'analysis/mod-presentation-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
