"""Focused original-gameplay mod admission, native controls and cache/link tests."""
from pathlib import Path
import argparse,hashlib,io,json,os,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool,source_mod,campaign_compiler,runtime_mod,package_resolver

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--source',type=Path,default=ROOT/'mods/asterion-signal.gro')
    parser.add_argument('--build',type=Path,default=ROOT/'build/native-windows/Release');args=parser.parse_args()
    source=args.source.resolve();exe=args.build.resolve();rom=ROOT/'orig/SSA.gba';outputs=[]
    with tempfile.TemporaryDirectory(prefix='gameplay-',dir=ROOT/'build') as tmp:
        work=Path(tmp);root=work/'source';tool.unpack(source,root)
        entries=campaign_compiler.compile_campaign(root,'asterion:campaign/main',tool)
        release=tool.manifest(root)['release']
        def package(data,path):tool.write_zip(path,runtime_mod.package(data,'campaign','asterion',release,'The Asterion Signal',tool));return path
        valid=package(entries,work/'valid.ssamod');bad=[]
        with zipfile.ZipFile(io.BytesIO(entries['maps/000.zip'])) as z:parts={n:z.read(n) for n in z.namelist()}
        offset=parts['scene.bin'].find(b'SSAGAME1');assert offset>=0
        for name,relative,value in [('count',8,65),('flags',10,16),('weapon',14,11),('health',16,0),('ammo',28,101),('reserved',20,1),('actor-type',4208,200),('actor-sector',4212,500),('actor-outside',4204,8000)]:
            changed=dict(parts);scene=bytearray(parts['scene.bin']);struct.pack_into('<H',scene,offset+relative,value);changed['scene.bin']=bytes(scene)
            data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/(name+'.ssamod')))
        for name,mutate in [('text',lambda s:s[:offset+108]+b'A'*2048+s[offset+2156:]),('truncated',lambda s:s[:-1])]:
            changed=dict(parts);changed['scene.bin']=mutate(parts['scene.bin']);data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/(name+'.ssamod')))
        missing=runtime_mod.package(entries,'campaign','asterion',release,'Asterion',tool);manifest=json.loads(missing['mod.json']);manifest['requiredCapabilities'].remove('original-gameplay-v1');missing['mod.json']=tool.dump(manifest)
        path=work/'capability.ssamod';tool.write_zip(path,missing);bad.append(path)
        motion=parts['scene.bin'].rfind(b'SSAMOVE1');assert motion>=0
        for name,relative,value in [('count',8,9),('sector',12,500),('kind',14,2),('speed',16,0),('wait',18,0),('radius',20,4096),('upper',24,0),('reserved',30,1)]:
            changed=dict(parts);scene=bytearray(parts['scene.bin']);struct.pack_into('<H',scene,motion+relative,value);changed['scene.bin']=bytes(scene)
            data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/('mover-'+name+'.ssamod')))
        missing=runtime_mod.package(entries,'campaign','asterion',release,'Asterion',tool);manifest=json.loads(missing['mod.json']);manifest['requiredCapabilities'].remove('sector-movers-v1');missing['mod.json']=tool.dump(manifest)
        path=work/'mover-capability.ssamod';tool.write_zip(path,missing);bad.append(path)
        changed=dict(parts);scene=bytearray(parts['scene.bin']);scene[50]|=8;changed['scene.bin']=bytes(scene)
        data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/'retired-low-rail.ssamod'))
        switches=parts['scene.bin'].rfind(b'SSASWCH1')
        if switches>=0:
            for name,relative,value in [('count',8,9),('reserved',10,1),('line',12,65535),('texture',16,65535),('mover',18,256),('actor',20,9),('unused-actor',20+126,1)]:
                changed=dict(parts);scene=bytearray(parts['scene.bin']);struct.pack_into('<H',scene,switches+relative,value);changed['scene.bin']=bytes(scene)
                data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/('switch-'+name+'.ssamod')))
            missing=runtime_mod.package(entries,'campaign','asterion',release,'Asterion',tool)
            manifest=json.loads(missing['mod.json']);manifest['requiredCapabilities'].remove('use-switches-v1');missing['mod.json']=tool.dump(manifest)
            path=work/'switch-capability.ssamod';tool.write_zip(path,missing);bad.append(path)
            changed=dict(parts);scene=bytearray(parts['scene.bin']);struct.pack_into('<H',scene,50,struct.unpack_from('<H',scene,50)[0]&~16);changed['scene.bin']=bytes(scene)
            data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/'switch-scene-flag.ssamod'))
        architecture=parts['scene.bin'].rfind(b'SSAARCH1')
        if architecture>=0:
            for name,relative,value in [('count',8,129),('reserved',10,1)]:
                changed=dict(parts);scene=bytearray(parts['scene.bin']);struct.pack_into('<H',scene,architecture+relative,value);changed['scene.bin']=bytes(scene)
                data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed);bad.append(package(data,work/('architecture-'+name+'.ssamod')))
            for name,mutate in [('type',lambda s:s[:architecture+12]+b'\x03'+s[architecture+13:]),
                                ('wet-start',lambda s:s[:architecture+12]+b'\x02'+s[architecture+13:]),
                                ('truncated',lambda s:s[:-1]),
                                ('undeclared',lambda s:s[:50]+bytes([s[50]&~32])+s[51:])]:
                changed=dict(parts);changed['scene.bin']=mutate(parts['scene.bin']);data=dict(entries);data['maps/000.zip']=tool.zip_bytes(changed)
                bad.append(package(data,work/('architecture-'+name+'.ssamod')))
            missing=runtime_mod.package(entries,'campaign','asterion',release,'Asterion',tool)
            manifest=json.loads(missing['mod.json']);manifest['requiredCapabilities'].remove('architecture-v1');missing['mod.json']=tool.dump(manifest)
            path=work/'architecture-capability.ssamod';tool.write_zip(path,missing);bad.append(path)
        env=dict(os.environ,SSA_PYTHON=sys.executable)
        def run(name,*arguments):
            r=subprocess.run([str(exe/name),*map(str,arguments)],cwd=ROOT,env=env,capture_output=True,text=True,timeout=180)
            print(r.stdout+r.stderr);assert r.returncode==0,r.stdout+r.stderr;outputs.append(r.stdout.strip())
        run('ssa_custom_gameplay_check.exe',rom,valid,*bad)
        run('ssa_custom_palette_check.exe',rom,valid)
        prepared=source_mod.prepare(source,rom,work/'cache');assert source_mod.prepare(source,rom,work/'cache')['cacheHit']
        profile=work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':[str(source)],'campaign':'asterion:campaign/main','overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool);linked_path=package(linked,work/'linked.ssamod')
        run('ssa_custom_gameplay_check.exe',rom,linked_path)
        run('ssa_mod_presentation_win32_check.exe',rom,valid)
        run('ssa_mod_presentation_win32_check.exe',rom,linked_path)
        run('ssa_native_game.exe',rom,'--mod',source,'--smoke','--mute','--smoke-frames','180')
    report=dict(result='pass',source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),maps=6,episodes=2,
        malformed_packages=len(bad),source_cache=True,linked=True,native=outputs,full_playthrough=False,
        original_rom_sha1=hashlib.sha1(rom.read_bytes()).hexdigest())
    (ROOT/'analysis/custom-gameplay-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
