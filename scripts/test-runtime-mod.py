"""Exercise compiled .ssamod delivery, strict admission and isolated consumers."""
import hashlib
import io
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
import struct
import warnings
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import runtime_mod
from link_fixtures import linked
from texture_fixtures import project,ROM

def main():
    exe=ROOT/'build/native-windows/Release';build=ROOT/'build';report={'result':'running','checks':[]}
    def run(args,cwd=ROOT,expected=0):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=120)
        output=result.stdout+result.stderr;report['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        assert result.returncode==expected,output
        print(output.strip());return output
    try:
        with tempfile.TemporaryDirectory(prefix='runtime-mod-',dir=build) as temporary:
            work=Path(temporary);profile=linked(work);backend=ROOT/'editors/slade-ssa/backend/ssa_tool.py'
            campaign=build/'ssa-linked-campaign.ssamod'
            run([sys.executable,backend,'export-mod',profile,'--output',campaign])
            with zipfile.ZipFile(campaign) as z:entries={name:z.read(name) for name in z.namelist()}
            bad=[]
            def emit(name,e):
                path=work/(name+'.ssamod');tool.write_zip(path,e);bad.append(path)
            m=json.loads(entries['mod.json'])
            assert not any(name.endswith('.zip') for name in entries)
            for key,value in [('format','ssa.mod'),('version',3),('version',2.0),('version',1),('id','base'),('id','a/b'),('id','x'*49),
                              ('release','01.2.3'),('release','1.2.1000000'),('title',''),('title','x'*128),('title','\u00e9'),
                              ('title','bad\nline'),('kind','sprites'),('payload','../content.zip'),('payloadSha256','0'*64),
                              ('baseRomSha256','0'*64),('requiredCapabilities',[]),('requiredCapabilities',['xm-v1']),
                              ('requiredCapabilities',runtime_mod.CAPS['campaign']*2),('requiredCapabilities',['original-walls-v1']),
                              ('requiredCapabilities',runtime_mod.CAPS['campaign']+['static-sprites-v1']),
                              ('requiredCapabilities',runtime_mod.CAPS['campaign']+['masked-portals-v1']),
                              ('dependencies',[]),('editor',{})]:
                obj=dict(m);obj[key]=value;e=dict(entries);e['mod.json']=tool.dump(obj);emit('manifest-'+str(len(bad)),e)
            for key in m:
                obj=dict(m);del obj[key];e=dict(entries);e['mod.json']=tool.dump(obj);emit('missing-'+key,e)
            for raw in [b'\xef\xbb\xbf'+entries['mod.json'],entries['mod.json']+b'garbage',
                        b'{"id":"extra",'+entries['mod.json'][1:],b'{"version":NaN}',b'{'*4097,
                        entries['mod.json'].replace(b'"version": 2',b'"version": 2e0'),
                        entries['mod.json'].replace(b'"id": "campaign"',b'"id": "camp\\u0000aign"')]:
                e=dict(entries);e['mod.json']=raw;emit('json-'+str(len(bad)),e)
            for name in ('missing-payload','extra-file','bad-inner','bad-crc'):
                e=dict(entries)
                if name=='missing-payload':del e['content/maps/000/scene.bin']
                elif name=='extra-file':e['extra']=b'0'
                elif name=='bad-inner':
                    e['content/maps/000/scene.bin']=b'invalid compiled consumer';obj=dict(m)
                    obj['payloadSha256']=runtime_mod.content_digest({k:v for k,v in e.items() if k!='mod.json'});e['mod.json']=tool.dump(obj)
                else:
                    path=work/(name+'.ssamod');raw=bytearray(tool.zip_bytes(e));raw[80]^=1;path.write_bytes(raw);bad.append(path);continue
                emit(name,e)
            # ZIP feature rejection is independent of manifest semantics.
            for name,compression,attribute in [('deflated',zipfile.ZIP_DEFLATED,0o100644),('link',zipfile.ZIP_STORED,0o120777)]:
                path=work/(name+'.ssamod')
                with zipfile.ZipFile(path,'w') as z:
                    for entry,data in entries.items():
                        info=zipfile.ZipInfo(entry);info.external_attr=attribute<<16;info.compress_type=compression;z.writestr(info,data)
                bad.append(path)
            path=work/'trailing.ssamod';path.write_bytes(campaign.read_bytes()+b'0');bad.append(path)
            def variants(package):
                with zipfile.ZipFile(package) as z:items={name:z.read(name) for name in z.namelist()}
                repacked=work/(package.stem+'-repacked.ssamod')
                with zipfile.ZipFile(repacked,'w') as z:
                    for name,data in reversed(list(items.items())):
                        info=zipfile.ZipInfo(name,(2026,10,24,13,0,0));info.external_attr=0o100600<<16;z.writestr(info,data)
                changed=work/(package.stem+'-changed.ssamod');meta=json.loads(items['mod.json']);meta['release']='0.1.1'
                items['mod.json']=tool.dump(meta);tool.write_zip(changed,items);return repacked,changed
            repacked,changed=variants(campaign)
            run([exe/'ssa_runtime_mod_check.exe',ROM,campaign,repacked,changed,*bad])
            # Unknown paths, path tricks, gaps and unexpected legacy nesting fail
            # even with a correctly recomputed logical-file digest.
            flat_bad=[]
            for name,replacement in [('unknown','content/unknown.bin'),('traversal','content/../scene.bin'),
                                     ('absolute','content//scene.bin'),('case','content/maps/000/Scene.bin'),
                                     ('gap','content/maps/015/scene.bin'),('nested','content/maps/000.zip')]:
                e=dict(entries);e[replacement]=e.pop('content/maps/000/scene.bin')
                obj=dict(m);obj['payloadSha256']=runtime_mod.content_digest({k:v for k,v in e.items() if k!='mod.json'})
                e['mod.json']=tool.dump(obj);path=work/(name+'.ssamod');tool.write_zip(path,e);flat_bad.append(path)
            path=work/'duplicate.ssamod'
            with warnings.catch_warnings(),zipfile.ZipFile(path,'w') as z:
                warnings.simplefilter('ignore',UserWarning)
                for name,data in list(entries.items())+[('content/maps/000/scene.bin',entries['content/maps/000/scene.bin'])]:
                    info=zipfile.ZipInfo(name);info.external_attr=0o100644<<16;z.writestr(info,data)
            flat_bad.append(path)
            run([exe/'ssa_runtime_mod_check.exe',ROM,campaign,repacked,changed,*flat_bad])
            bad.extend(flat_bad)
            # Old nested v1 delivery remains loadable with its previous identity.
            import package_resolver
            compiled,lock,_=package_resolver.build(profile,tool)
            legacy=work/'legacy.ssamod';tool.write_zip(legacy,runtime_mod.package(compiled,'campaign','campaign','0.1.0','Legacy',tool,version=1))
            legacy_repacked,legacy_changed=variants(legacy)
            run([exe/'ssa_runtime_mod_check.exe',ROM,legacy,legacy_repacked,legacy_changed])
            # The maximum linked campaign fills all 53 allowed flat entries.
            maximum={k:v for k,v in compiled.items() if not k.startswith('maps/')}
            meta=bytearray(compiled['campaign.bin'][:272]);struct.pack_into('<H',meta,8,16)
            record=compiled['campaign.bin'][272:408]
            for i in range(16):
                meta+=f'campaign:map/test{i:02}'.encode().ljust(128,b'\0')+record[128:130]+struct.pack('<HI',i+1 if i<15 else 65535,0)
                maximum[f'maps/{i:03}.zip']=compiled['maps/000.zip']
            maximum['campaign.bin']=bytes(meta);max_path=work/'maximum.ssamod'
            tool.write_zip(max_path,runtime_mod.package(maximum,'campaign','campaign','0.1.0','Maximum',tool))
            max_repacked,max_changed=variants(max_path)
            run([exe/'ssa_runtime_mod_check.exe',ROM,max_path,max_repacked,max_changed])
            # Escaped keys, arbitrary key/capability order and hash letter case are valid JSON.
            obj=dict(reversed(list(m.items())));obj['requiredCapabilities'].reverse();obj['baseRomSha256']=obj['baseRomSha256'].upper()
            e=dict(entries);e['mod.json']=tool.dump(obj).replace(b'"id"',b'"\\u0069d"')
            valid=work/'escaped.ssamod';tool.write_zip(valid,e)
            run([exe/'ssa_runtime_mod_check.exe',ROM,valid,valid,changed])
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):(work/name).write_bytes(b'original profile sentinel')
            saves=work/'checkpoints'
            common=[exe/'ssa_native_game.exe',ROM,'--mod',campaign,'--smoke','--mute','--campaign-walk-test','--campaign-save-dir',saves,'--smoke-frames']
            assert 'entered map 2/2' in run([*common,'65'],work)
            resumed=list(common);resumed[3]=repacked
            assert 'Custom campaign complete' in run([*resumed,'600'],work)
            assert len(list(saves.glob('*.ssacp')))==1
            resumed[3]=changed;assert 'map 1/2' in run([*resumed,'1'],work)
            assert len(list(saves.glob('*.ssacp')))==2
            run([*common,'1','--level','0'],work,2)
            run([*common,'1','--save-file',work/'forbidden.dat'],work,2)
            # Actual compile-and-play shortcut: loose, packed and linked source.
            packed=work/'source.ssaproj';tool.pack(work/'campaign',packed)
            for source in (work/'campaign',packed,profile):
                run([sys.executable,ROOT/'scripts/play-mod.py',source,'--game',exe/'ssa_native_game.exe',
                     '--rom',ROM,'--smoke-frames','2'],work)
            for family,level in [('egypt',0),('rome',6)]:
                source=project(work/family,family,count=1);package=build/f'ssa-{family}-textures.ssamod'
                run([sys.executable,backend,'export-mod',source,'--rom',ROM,'--output',package])
                repacked,changed=variants(package);run([exe/'ssa_runtime_mod_check.exe',ROM,package,repacked,changed])
                args=[exe/'ssa_native_game.exe',ROM,'--mod',package,'--smoke','--mute','--smoke-frames','2']
                assert 'Runtime mod: textures' in run([*args,'--level',str(level)],work)
                run(args,work);run([*args,'--level',str(6 if not level else 0)],work)
                run([*args,'--level',str(level),'--campaign-new'],work,2)
                run([sys.executable,ROOT/'scripts/play-mod.py',source,'--game',exe/'ssa_native_game.exe',
                     '--rom',ROM,'--smoke-frames','2'],work)
                import base_textures
                old=work/(family+'-legacy.ssamod')
                tool.write_zip(old,runtime_mod.package(base_textures.compile_overrides(source,ROM,tool),
                    'textures','textures','0.1.0','Legacy walls',tool,version=1))
                old_repacked,old_changed=variants(old)
                run([exe/'ssa_runtime_mod_check.exe',ROM,old,old_repacked,old_changed])
            for name in ('save.dat','settings.dat','scores.dat','multiplayer.dat'):assert (work/name).read_bytes()==b'original profile sentinel'
            assert not (work/'forbidden.dat').exists()
            assert hashlib.sha256(ROM.read_bytes()).hexdigest()=='f3eafb3cb3a7e19d4a0daad87a6d60e9250b2a4e1075779aca8af1b1e3981258'
            report.update(result='pass',malformed_packages=len(bad),consumers=['linked-campaign','egypt-walls','rome-walls'],
                          outer_metadata_independent=True,release_bound_checkpoints=True,original_profiles_unchanged=True,
                          flat_version=2,legacy_version_1=True,maximum_flat_entries=53,compile_and_play_sources=5,
                          original_campaign_playthrough=False)
    finally:
        (ROOT/'analysis/modding-runtime-package-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')

if __name__=='__main__':main()
