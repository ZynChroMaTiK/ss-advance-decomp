"""Bounded live artwork reload, source leases, native ownership and frontend gate."""
from pathlib import Path
import copy,hashlib,json,os,shutil,struct,subprocess,sys,tempfile,zipfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,map_compiler,map_source,campaign_compiler,runtime_mod,mod_browser,source_mod
from catalog import definition
from fence_fixtures import populate
from map_fixtures import text
from png_profile import encode,decode

def main():
    output=ROOT/'build/live-reload';output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temporary:
        work=Path(temporary);root=work/'source';tool.init(root,'reload');tool.new_map(root,'first')
        source,fence=populate(root,tool,objects=True);manifest=tool.manifest(root)
        palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
        wall=tool.read_json(root/'definitions/material/wall.material.json')
        mpath=root/manifest['assets']['reload:map/first'];m=tool.read_json(mpath)
        m.update(gameplay={'title':'Live artwork'},exits={'exit':'end'})
        source['sector'][2]['user_ssa_exit']='exit';tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
        # Custom sky and static scenery exercise independent owned image banks.
        sky=definition('sky','reload','test');sky['image']='images/sky.png';m['sky']=sky['id']
        tool.write_atomic(root/sky['image'],encode(640,120,bytes([24])*76800,palette,False))
        sp='definitions/sky/test.sky.json';manifest['assets'][sky['id']]=sp;tool.write_atomic(root/sp,tool.dump(sky))
        tool.write_atomic(mpath,tool.dump(m))
        c=definition('campaign','reload','main');c.update(title='Live artwork',maps=[m['id']],entryMap=m['id'])
        cp='definitions/campaign/main.campaign.json';manifest['assets'][c['id']]=cp;tool.write_atomic(root/cp,tool.dump(c));tool.save_manifest(root,manifest)
        def compile_map(name):
            entries=map_compiler.compile_map(root,m['id'],tool,campaign=True);dest=output/(name+'.zip');tool.write_zip(dest,entries);return dest
        def package(name):
            entries=campaign_compiler.compile_campaign(root,c['id'],tool);dest=output/(name+'.ssamod')
            tool.write_zip(dest,runtime_mod.package(entries,'campaign','reload','0.1.0','Live artwork',tool));return dest
        old=compile_map('old');oldpack=package('old');original=work/'original';shutil.copytree(root,original)
        def revised_pixels(im,path):
            pixels=bytearray((v+7)%254+1 if v else 0 for v in im['pixels'])
            if path.name.startswith('fence'):
                pixels[0]=0;pixels[8*64+8]=38  # Change the binary fence holes too.
            return bytes(pixels)
        for path in (root/'images').glob('*.png'):
            im=decode(path.read_bytes(),palette)
            tool.write_atomic(path,encode(im['width'],im['height'],revised_pixels(im,path),palette,im['masked']))
        new=compile_map('new');newpack=package('new');bad=[]
        # Valid yet incompatible edits must classify as restart, never partially apply.
        path=root/wall['image'];original_image=path.read_bytes()
        tool.write_atomic(path,encode(32,32,bytes([17])*1024,palette))
        bad.append(compile_map('dimension'));tool.write_atomic(path,original_image)
        changed=copy.deepcopy(m);changed['gameplay']['title']='Changed gameplay metadata';tool.write_atomic(mpath,tool.dump(changed));bad.append(compile_map('metadata'));tool.write_atomic(mpath,tool.dump(m))
        changed=copy.deepcopy(source);changed['sector'][0]['heightceiling']+=32;tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(changed)));bad.append(compile_map('geometry'));tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
        invalid=output/'invalid.zip';invalid.write_bytes(new.read_bytes()[:-1]);bad.append(invalid)
        with zipfile.ZipFile(new) as z:entries={n:z.read(n) for n in z.namelist()}
        scene=bytearray(entries['scene.bin']);scene[54]^=1
        palette_change=output/'palette.zip';tool.write_zip(palette_change,{**entries,'scene.bin':bytes(scene)});bad.append(palette_change)
        command=[ROOT/'build/native-windows/Release/ssa_live_reload_check.exe',ROOT/'orig/SSA.gba',old,new,oldpack,newpack,*bad]
        result=subprocess.run(list(map(str,command)),capture_output=True,text=True,timeout=180)
        log=result.stdout+result.stderr;(output/'native.log').write_text(log);print(log);assert result.returncode==0
        # An eight-direction/two-pose shared bank must keep timeline and pivots.
        sprite=tool.read_json(root/'definitions/sprite/prop.sprite.json')
        obj=tool.read_json(root/'definitions/object/prop.object.json')
        sprite.update(directions=8,frames=[dict(name=f'd{d}f{f}',rect=[d*32,f*32,32,32],pivot=[16,32]) for d in range(8) for f in range(2)])
        animation=definition('animation','reload','prop');animation.update(sprite=sprite['id'],sequences={'idle':{'frames':[{'frame':'d0f0','ticks':3},{'frame':'d0f1','ticks':5}],'loop':True}})
        obj['animation']=animation['id']
        for kind,value in (('sprite',sprite),('object',obj),('animation',animation)):
            path=f'definitions/{kind}/prop.{kind}.json';tool.write_atomic(root/path,tool.dump(value));manifest['assets'][value['id']]=path
        tool.save_manifest(root,manifest)
        tool.write_atomic(mpath,tool.dump({**m,'spatialProfile':'sector-tree'}))
        animated_source=copy.deepcopy(source);animated_source['thing'].append(dict(source['thing'][-1],x=640,user_ssa_id='second-prop'))
        tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(animated_source)))
        pixels=bytes(20+(x//32)*2+y//32 if 4<=x%32<28 and 2<=y%32<32 else 0 for y in range(64) for x in range(256))
        tool.write_atomic(root/'images/prop.png',encode(256,64,pixels,palette,True))
        ao=compile_map('animated-old');ap=package('animated-old')
        for path in (root/'images').glob('*.png'):
            im=decode(path.read_bytes(),palette);tool.write_atomic(path,encode(im['width'],im['height'],bytes(v+1 if 0<v<254 else v for v in im['pixels']),palette,im['masked']))
        an=compile_map('animated-new');aq=package('animated-new')
        animated=subprocess.run(list(map(str,[command[0],ROOT/'orig/SSA.gba',ao,an,ap,aq,*bad])),capture_output=True,text=True,timeout=180)
        animated_log=animated.stdout+animated.stderr;(output/'animated-native.log').write_text(animated_log);print(animated_log);assert animated.returncode==0
        # Restore the static revised source for native frontend comparisons.
        shutil.copytree(original,work/'static-new');root=work/'static-new'
        for path in (root/'images').glob('*.png'):
            im=decode(path.read_bytes(),palette);tool.write_atomic(path,encode(im['width'],im['height'],revised_pixels(im,path),palette,im['masked']))
        # Source recompilation owns reader leases and old/new sources remain intact.
        cache=work/'cache';a=source_mod.prepare(original,ROOT/'orig/SSA.gba',cache,lease_pid=os.getpid());b=source_mod.prepare(root,ROOT/'orig/SSA.gba',cache,lease_pid=os.getpid())
        assert a['key']!=b['key'] and Path(a['path']).is_file() and Path(b['path']).is_file()
        assert source_mod.prepare(root,ROOT/'orig/SSA.gba',cache,lease_pid=os.getpid())['cacheHit']
        catalogue=work/'mods';catalogue.mkdir();shutil.copytree(root,catalogue/'source')
        receipt=mod_browser.discover(catalogue,ROOT/'orig/SSA.gba',cache,disabled=set(),lease_pid=os.getpid(),reload_sources=True)
        assert receipt[:8]==b'SSAMENU3' and str((catalogue/'source').resolve()).encode('utf-16-le') in receipt and b'reload:campaign/main\0' in receipt
        receipt_path=work/'menu.bin';receipt_path.write_bytes(receipt)
        env=dict(os.environ,SSA_PYTHON=sys.executable,LOCALAPPDATA=str(work/'local'))
        command=[ROOT/'build/native-windows/Release/ssa_live_reload_win32_check.exe',ROOT/'orig/SSA.gba',old,new,output/'geometry.zip',oldpack,root,receipt_path]
        frontend=subprocess.run(list(map(str,command)),capture_output=True,text=True,env=env,timeout=180)
        frontend_log=frontend.stdout+frontend.stderr;(output/'frontend.log').write_text(frontend_log);print(frontend_log);assert frontend.returncode==0
        archived=work/'archive-mods';archived.mkdir();packed=archived/'revised.gro';tool.pack(root,packed)
        packed_receipt=work/'packed-menu.bin';packed_receipt.write_bytes(mod_browser.discover(archived,ROOT/'orig/SSA.gba',cache,disabled=set(),lease_pid=os.getpid(),reload_sources=True))
        command[-2:]=[packed,packed_receipt]
        packed_test=subprocess.run(list(map(str,command)),capture_output=True,text=True,env=env,timeout=180)
        packed_log=packed_test.stdout+packed_test.stderr;(output/'packed-frontend.log').write_text(packed_log);print(packed_log);assert packed_test.returncode==0
        report={'result':'pass','scope':'current-map indexed artwork, explicit restart boundary','native':log.strip(),'animated_native':animated_log.strip(),'incompatible_cases':4,'campaign_metadata_rejections':3,'invalid_cases':1,'prepared_generation_leases':True,'browser_source_receipt':True}
        report['frontend']=frontend_log.strip()
        report['packed_frontend']=packed_log.strip()
        backend=ROOT/'editors/slade-ssa/backend'
        files=sorted(p for p in backend.iterdir() if p.suffix=='.py' or p.name.endswith('.bin.z'))
        for distribution in (ROOT/'build/native-windows/Release/mod-tools',ROOT/'build/slade-ssa/bin/Release/ssa'):
            assert all((distribution/p.name).read_bytes()==p.read_bytes() for p in files)
        report.update(roadmap_entry=13,entry_status='complete within documented artwork boundary',retained_delivered=15,
                      backend_files=len(files),backend_distributions_identical=True,
                      executable_sha256={name:hashlib.sha256((ROOT/'build/native-windows/Release'/name).read_bytes()).hexdigest()
                                         for name in ('ssa_native_game.exe','ssa_live_reload_check.exe','ssa_live_reload_win32_check.exe')})
        (ROOT/'analysis/live-reload-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
