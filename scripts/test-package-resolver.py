"""Resolve, compile and play a multi-package campaign with a texture override."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool
import package_resolver as resolver
from link_fixtures import linked


def main():
    build=ROOT/'build';exe=build/'native-windows/Release';evidence={'result':'running','checks':[]}
    def run(args,cwd=ROOT,contains=None):
        result=subprocess.run([str(a) for a in args],cwd=cwd,capture_output=True,text=True,timeout=120)
        output=result.stdout+result.stderr;evidence['checks'].append({'command':[str(a) for a in args],'exit_code':result.returncode,'output':output})
        assert result.returncode==0,output
        if contains:assert contains in output,output
        print(output.strip())
    try:
        with tempfile.TemporaryDirectory(prefix='package-validation-',dir=build) as temporary:
            work=Path(temporary);profile=linked(work)
            output=build/'ssa-linked-campaign.zip'
            packaged=build/'slade-ssa/bin/Release/ssa/ssa_tool.py'
            run([sys.executable,packaged,'link-campaign',profile,'--output',output],contains='Package order: campaign, patch')
            entries,lock,_=resolver.build(profile,tool);assert output.read_bytes()==tool.zip_bytes(entries)
            run([exe/'ssa_campaign_preview_check.exe',ROOT/'orig/SSA.gba',output])
            # Reproducible source package examples for authoring, independent of temporary paths.
            for name in ('campaign','patch'):
                root=work/name
                tool.write_project_zip(build/f'ssa-link-{name}.ssaproj',{p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()})
            example=tool.read_json(profile);example['packages']=['ssa-link-patch.ssaproj','ssa-link-campaign.ssaproj']
            (build/'ssa-link.profile.json').write_bytes(tool.dump(example))
            assert resolver.build(build/'ssa-link.profile.json',tool)[0]==entries
            repacked=work/'repacked.zip'
            with zipfile.ZipFile(output) as z:items=[(i,z.read(i)) for i in z.namelist()]
            with zipfile.ZipFile(repacked,'w') as z:
                for name,data in items:
                    info=zipfile.ZipInfo(name,(2026,10,24,10,0,0));info.external_attr=0o100600<<16;z.writestr(info,data)
            manifest=tool.read_json(work/'patch/mod.json');manifest['release']='0.1.1';(work/'patch/mod.json').write_bytes(tool.dump(manifest))
            changed=work/'changed.zip';resolver.export(profile,changed,tool)
            bad=[]
            for name,mutate in [('lock-hash',lambda e:e.__setitem__('content.lock.json',e['content.lock.json']+b' ')),
                                ('signature',lambda e:e.__setitem__('resolution.bin',b'BADLINK1'+e['resolution.bin'][8:])),
                                ('length',lambda e:e.__setitem__('resolution.bin',e['resolution.bin']+b'0')),
                                ('profile',lambda e:e.__setitem__('campaign.json',b'{"format":"ssa.campaign-preview","version":3}\n')),
                                ('missing-lock',lambda e:e.pop('content.lock.json'))]:
                e=dict(entries);mutate(e);path=work/(name+'.zip');tool.write_zip(path,e);bad.append(path)
            run([exe/'ssa_campaign_link_check.exe',output,repacked,changed,*bad])
            saves=work/'saves'
            args=[exe/'ssa_native_game.exe',ROOT/'orig/SSA.gba','--campaign-preview',output,'--campaign-save-dir',saves,'--smoke','--campaign-walk-test','--mute','--smoke-frames']
            run([*args,'65'],work,contains='entered map 2/2')
            resumed=list(args);resumed[3]=repacked
            run([*resumed,'600'],work,contains='map 2/2')
            assert len(list(saves.glob('*.ssacp')))==1
            resumed[3]=changed;run([*resumed,'1'],work,contains='map 1/2')
            assert len(list(saves.glob('*.ssacp')))==2
            evidence.update(result='pass',order=lock['order'],overrides=lock['overrides'],invalid_packages=len(bad),
                            preview_sha256=hashlib.sha256(output.read_bytes()).hexdigest(),container_independent_resume=True)
    finally:
        (ROOT/'analysis/modding-package-resolution-validation.json').write_text(json.dumps(evidence,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':main()
