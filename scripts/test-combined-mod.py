"""One editable source supplies a campaign and original graphics; isolated tests."""
from pathlib import Path
import copy,json,os,struct,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(ROOT/'editors/slade-ssa/backend'),str(ROOT/'editors/slade-ssa/tests')]
import ssa_tool as tool,base_graphics,campaign_compiler,runtime_mod,source_mod,mod_browser
from campaign_fixtures import campaign
from png_profile import encode
ROM=ROOT/'orig/SSA.gba'


def run(args,output,name):
    result=subprocess.run([str(a) for a in args],cwd=ROOT,env=dict(os.environ,SSA_PYTHON=sys.executable),capture_output=True,text=True,timeout=240)
    log=result.stdout+result.stderr;(output/(name+'.log')).write_text(log);print(log);result.check_returncode();return log


def main():
    output=ROOT/'build/combined-mod';output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        work=Path(temp).resolve();root=work/'source';identity=campaign(root)
        before=campaign_compiler.compile_campaign(root,identity,tool)
        data=ROM.read_bytes();assets=base_graphics.catalog(data);base_graphics.declare_palettes(root,data,tool)
        keys=[next(k for k in assets if k.startswith('actor/')), 'sprite/000','wall/egypt/000/0']
        manifest=tool.manifest(root);manifest['graphics']={}
        for key in keys:
            im=assets[key];pixels=bytearray(im['pixels'])
            for i,p in enumerate(pixels):
                if p:pixels[i]=1 if p!=1 else 2
            name='replacements/'+key+'.png';manifest['graphics'][key]=name
            tool.write_atomic(root/name,encode(im['width'],im['height'],pixels,im['palette'],im.get('masked',False)))
        tool.save_manifest(root,manifest)
        assert before==campaign_compiler.compile_campaign(root,identity,tool)
        entries={**before,'graphics.bin':base_graphics.compile_overrides(root,ROM,tool)['graphics.bin']}
        package=runtime_mod.package(entries,'campaign','campaign','0.1.0','Combined',tool)
        good=output/'good.ssamod';tool.write_zip(good,package)
        changed=output/'changed.ssamod';tool.write_zip(changed,runtime_mod.package(entries,'campaign','campaign','0.1.1','Combined',tool))
        bad=[]
        def save(name,p):
            path=output/(name+'.ssamod');tool.write_zip(path,p);bad.append(path)
        for cap in ('campaign-replacements-v1','original-graphics-v1'):
            p=dict(package);m=json.loads(p['mod.json']);m['requiredCapabilities'].remove(cap);p['mod.json']=tool.dump(m);save('missing-'+cap,p)
        p=dict(package);del p['content/graphics.bin'];m=json.loads(p['mod.json']);m['payloadSha256']=runtime_mod.content_digest({k:v for k,v in p.items() if k!='mod.json'});p['mod.json']=tool.dump(m);save('missing-graphics',p)
        p=dict(package);p['content/graphics.bin']=b'corrupt';m=json.loads(p['mod.json']);m['payloadSha256']=runtime_mod.content_digest({k:v for k,v in p.items() if k!='mod.json'});p['mod.json']=tool.dump(m);save('invalid-graphics',p)
        try:runtime_mod.package(entries,'campaign','campaign','0.1.0','Combined',tool,version=1)
        except ValueError:pass
        else:raise AssertionError('legacy combined delivery accepted')
        # Both prepared consumers must share one browser owner and retain their types.
        cache=work/'cache';graphics=source_mod.prepare(root,ROM,cache);combined=source_mod.prepare(root,ROM,cache,identity)
        assert graphics['kind']=='graphics' and combined['kind']=='campaign' and graphics['key']!=combined['key']
        assert source_mod.prepare(root,ROM,cache,identity)['cacheHit']
        mods=work/'mods';mods.mkdir();tool.pack(root,mods/'combined.gro')
        receipt=mod_browser.discover(mods,ROM,cache);assert struct.unpack_from('<II',receipt,8)==(1,2)
        assert struct.unpack_from('<III',receipt,208)==(0,3,0)
        assert struct.unpack_from('<III',receipt,208+5196)==(0,1,2)
        native=run([ROOT/'build/native-windows/Release/ssa_runtime_mod_check.exe',ROM,good,good,changed,*bad],output,'native')
        frontend=run([ROOT/'build/native-windows/Release/ssa_graphics_frontend_win32_check.exe',ROM,mods,work/'save.dat','combined'],output,'frontend')
        (ROOT/'analysis/combined-mod-validation.json').write_text(json.dumps(dict(result='passed',native_malformed_cases=len(bad),native=native,frontend=frontend),indent=2)+'\n')


if __name__=='__main__':main()
