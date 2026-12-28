"""Exercise authored XM through source preparation, native admission and mixing."""
from pathlib import Path
import hashlib, json, os, runpy, struct, subprocess, sys, tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool, campaign_compiler, package_resolver, runtime_mod, source_mod
from campaign_fixtures import campaign
from texture_fixtures import ROM

def main():
    report={'date':'2026-10-25','result':'running'}
    with tempfile.TemporaryDirectory(prefix='xm-music-',dir=ROOT/'build') as temporary:
        work=Path(temporary);root=work/'campaign';identity=campaign(root)
        melody=runpy.run_path(str(ROOT/'editors/slade-ssa/examples/modding-showcase/create.py'))['music']()
        track=work/'example.xm';track.write_bytes(melody)
        tool.add(root,'music','main');m=tool.manifest(root);mid=m['id']+':music/main'
        definition=tool.read_json(root/m['assets'][mid]);definition['module']='music/example.xm'
        tool.write_atomic(root/definition['module'],melody);tool.write_atomic(root/m['assets'][mid],tool.dump(definition))
        for key,path in m['assets'].items():
            obj=tool.read_json(root/path)
            if obj['format']=='ssa.map':obj['music']={'level':mid};tool.write_atomic(root/path,tool.dump(obj))
        entries=campaign_compiler.compile_campaign(root,identity,tool)
        preview=work/'campaign.zip';tool.write_zip(preview,entries)
        source=work/'music.gro';tool.pack(root,source)
        prepared=source_mod.prepare(source,ROM,work/'cache')
        assert source_mod.prepare(source,ROM,work/'cache')['cacheHit']
        profile=work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':['music.gro'],'campaign':identity,'overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool)
        lp=work/'linked.ssamod';tool.write_zip(lp,runtime_mod.package(linked,'campaign',m['id'],m['release'],m['title'],tool))
        bad=[]
        for name,offset,value in [('signature',0,0),('count',8,17),('offset',16,0),('gain',24,4*65536+1),('repeat',28,2),('xm-signature',16+32,0)]:
            edited=dict(entries);blob=bytearray(edited['music.bin']);struct.pack_into('<I',blob,offset,value);edited['music.bin']=bytes(blob)
            path=work/(name+'.ssamod');tool.write_zip(path,runtime_mod.package(edited,'campaign',m['id'],m['release'],m['title'],tool));bad.append(path)
        no_cap=runtime_mod.package(entries,'campaign',m['id'],m['release'],m['title'],tool)
        meta=json.loads(no_cap['mod.json']);meta['requiredCapabilities'].remove('xm-music-v1');no_cap['mod.json']=tool.dump(meta)
        path=work/'missing-cap.ssamod';tool.write_zip(path,no_cap);bad.append(path)
        exe=ROOT/'build/native-windows/Release'
        result=subprocess.run([str(exe/'ssa_xm_music_check.exe'),str(ROM),str(track),prepared['path'],str(preview),str(lp),*map(str,bad)],capture_output=True,text=True,timeout=60)
        print(result.stdout+result.stderr);assert result.returncode==0,result.stderr
        report['native']=result.stdout.strip();report['malformed_packages']=len(bad)
        env=dict(os.environ,SSA_PYTHON=sys.executable)
        for source,option in [(source,'--mod'),(profile,'--mod'),(preview,'--campaign-preview')]:
            result=subprocess.run([str(exe/'ssa_native_game.exe'),str(ROM),option,str(source),'--smoke','--mute','--smoke-frames','3'],cwd=work,env=env,capture_output=True,text=True,timeout=120)
            assert result.returncode==0,result.stdout+result.stderr
        report.update(result='pass',native_launches=3,source_cache_reused=True,original_rom_sha1=hashlib.sha1(ROM.read_bytes()).hexdigest())
    (ROOT/'analysis/xm-music-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
if __name__=='__main__':main()
