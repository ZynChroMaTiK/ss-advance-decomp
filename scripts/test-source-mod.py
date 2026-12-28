"""Direct Windows source-mod loading and persistent cache invalidation."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
from campaign_fixtures import campaign
from link_fixtures import linked
from texture_fixtures import project,ROM

def main():
    report={'date':'2026-10-25','result':'running','checks':[]}
    game=ROOT/'build/native-windows/Release/ssa_native_game.exe'
    env=dict(os.environ,SSA_PYTHON=sys.executable)
    def run(source,work,cache,expected=0,extra=()):
        args=[str(game),str(ROM),'--mod',str(source),'--smoke','--mute','--smoke-frames','2',*extra]
        if cache is not None:args+=['--cache-dir',str(cache)+os.sep]
        result=subprocess.run(args,cwd=work,env=env,capture_output=True,text=True,encoding='utf-8',timeout=120)
        output=result.stdout+result.stderr;print(output,flush=True)
        report['checks'].append({'source':str(source),'exit_code':result.returncode,'output':output})
        assert result.returncode==expected,output
        return output
    try:
        with tempfile.TemporaryDirectory(prefix='gro-native-',dir=ROOT/'build') as temporary:
            work=Path(temporary);root=work/'mod & spaces';campaign(root);cache=work/'cache & spaces'
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):(work/name).write_bytes(b'normal profile sentinel')
            packed=work/'editable & spaces.gro';tool.pack(root,packed)
            first=run(packed,work,cache);assert 'Mod cache: prepared' in first
            assert 'Mod cache: reused' in run(packed,work,cache)
            legacy=work/'legacy-editable.ssm';legacy.write_bytes(packed.read_bytes())
            assert 'Mod cache: reused' in run(legacy,work,cache)
            assert 'Mod cache: reused' in run(root,work,cache)
            # Exercise default AppData, including Microsoft Store Python redirection.
            with tempfile.TemporaryDirectory(prefix='ssa-cache-check-',dir=os.environ['LOCALAPPDATA']) as local:
                env['LOCALAPPDATA']=local
                try:
                    assert 'Mod cache: prepared' in run(packed,work,None)
                    assert 'Mod cache: reused' in run(packed,work,None)
                finally:env['LOCALAPPDATA']=os.environ['LOCALAPPDATA']
            with zipfile.ZipFile(packed) as z:files={name:z.read(name) for name in z.namelist()}
            m=json.loads(files['mod.json']);m['title']='Edited source archive';files['mod.json']=tool.dump(m)
            tool.write_zip(packed,files);assert 'Mod cache: prepared' in run(packed,work,cache)
            blobs=list(cache.rglob('content.bin'));assert len(blobs)==2
            for blob in blobs:blob.write_bytes(b'damaged cache')
            assert 'Mod cache: prepared' in run(packed,work,cache)
            for blob in cache.rglob('content.bin'):blob.unlink()
            assert 'Mod cache: prepared' in run(packed,work,cache)
            valid=packed.read_bytes();files['maps/first.udmf']=b'not a map';tool.write_zip(packed,files)
            failed=run(packed,work,cache,1);assert 'no cached fallback' in failed
            packed.write_bytes(valid)
            old=work/'legacy.ssaproj';tool.pack(root,old);run(old,work,cache)
            link=work/'linked';link.mkdir();profile=linked(link);run(profile,work,cache)
            for family in ('egypt','rome'):
                folder=project(work/family,family,count=1);mod=work/(family+'.gro');tool.pack(folder,mod)
                assert 'Runtime mod: textures' in run(mod,work,cache)
                assert 'Mod cache: reused' in run(folder,work,cache)
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):
                assert (work/name).read_bytes()==b'normal profile sentinel'
            assert not list(cache.rglob('*.ssacp'))
            report.update(result='pass',source_formats=['gro','legacy-ssm','directory','legacy-ssaproj','linked-json'],
                source_edits_invalidate=True,corrupt_cache_rebuilds=True,missing_cache_rebuilds=True,
                invalid_edits_never_fallback=True,normal_profiles_unchanged=True,
                default_appdata_and_explicit_cache=True,
                original_rom_sha256=hashlib.sha256(ROM.read_bytes()).hexdigest())
    finally:
        (ROOT/'analysis/modding-source-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':main()
