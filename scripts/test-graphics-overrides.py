"""Original graphics authoring, native admission, application and cache checks."""
from pathlib import Path
import sys,json,struct,hashlib,subprocess,tempfile,os
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool,base_graphics as graphics,base_textures,runtime_mod,source_mod
from png_profile import encode

def main():
    work=ROOT/'build/graphics-overrides';work.mkdir(exist_ok=True);source=work/'source';rom=ROOT/'orig/SSA.gba'
    if not source.exists():tool.init(source,'graphics-test')
    graphics.declare_palettes(source,base_textures.read_rom(rom),tool)
    catalog=graphics.catalog(base_textures.read_rom(rom));m=tool.manifest(source);m['graphics']={}
    actor=next(k for k in catalog if k.startswith('actor/'))
    keys=['wall/egypt/000/0','wall/rome/000/0',actor,'sprite/000','sky/egypt','sky/rome','sky/egypt/upper','sky/rome/upper']+[f'menu/{i:02}' for i in range(8)]+['netricsa/00','story/00']
    for key in keys:
        im=catalog[key];pixels=bytearray(im['pixels'])
        # Change a whole original tile for visible, deterministic fixtures.
        for i in range(min(8,len(pixels))):pixels[i]=1 if pixels[i]!=1 else 2
        path='graphics/'+key+'.png';tool.write_atomic(source/path,encode(im['width'],im['height'],pixels,im['palette'],im.get('masked',False)));m['graphics'][key]=path
    tool.save_manifest(source,m);entries=graphics.compile_overrides(source,rom,tool)
    def pack(e,path):tool.write_zip(path,runtime_mod.package(e,'graphics','graphics-test','0.1.0','Graphics Test',tool));return path
    valid=pack(entries,work/'valid.ssamod');bad=[];original=entries['graphics.bin']
    for name,at,fmt,value in [('kind',48,'H',5),('target',50,'H',9999),('width',54,'H',999),('reserved',58,'H',1),('length',60,'I',0xffffffff),('count',8,'I',4097),('header-reserved',12,'I',1)]:
        data=bytearray(original);struct.pack_into('<'+fmt,data,at,value);bad.append(pack({**entries,'graphics.bin':bytes(data)},work/(name+'.ssamod')))
    for name,data in [('truncated',original[:-1]),('extra',original+b'\0')]:bad.append(pack({**entries,'graphics.bin':data},work/(name+'.ssamod')))
    wrong=runtime_mod.package(entries,'graphics','graphics-test','0.1.0','Graphics Test',tool)
    manifest=json.loads(wrong['mod.json']);manifest['requiredCapabilities']=['original-walls-v1'];wrong['mod.json']=tool.dump(manifest);tool.write_zip(work/'capability.ssamod',wrong);bad.append(work/'capability.ssamod')
    result=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_overrides_check.exe'),str(rom),str(valid),*map(str,bad)],capture_output=True,text=True)
    print(result.stdout,end='');print(result.stderr,end='');result.check_returncode()
    # Admit every imported target, not only the small changed-image fixture.
    # Original pixels are intentional here: this is format coverage, not artwork.
    records=[]
    for key,im in catalog.items():
        data=graphics.payload(im,im['pixels']);record=struct.pack('<6HI',im['kind'],im['a'],im['b'],im['width'],im['height'],0,len(data))+data
        records.append(((im['kind'],im['a'],im['b']),record))
    records.sort();all_data=b'SSAGFX02'+struct.pack('<II',len(records),0)+bytes.fromhex(base_textures.SHA256)+b''.join(r for _,r in records)
    all_path=pack({'graphics.bin':all_data,'preview.json':graphics.PROFILE},work/'all-targets.ssamod')
    all_result=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_overrides_check.exe'),str(rom),str(all_path)],capture_output=True,text=True)
    print(all_result.stdout,end='');print(all_result.stderr,end='');all_result.check_returncode()
    cache_scope=tempfile.TemporaryDirectory(prefix='cache-',dir=work);cache=Path(cache_scope.name)
    archive=work/'fixture.gro';tool.pack(source,archive);first=source_mod.prepare(archive,rom,cache);second=source_mod.prepare(archive,rom,cache);assert second['cacheHit'] and first['key']==second['key']
    path=source/m['graphics']['sky/egypt'];im=catalog['sky/egypt'];pixels=bytearray(im['pixels']);pixels[-1]^=1
    tool.write_atomic(path,encode(im['width'],im['height'],pixels,im['palette']));tool.pack(source,archive);third=source_mod.prepare(archive,rom,cache);assert third['key']!=second['key'] and not third['cacheHit']
    tool.write_atomic(path,b'bad PNG')
    try:source_mod.prepare(source,rom,cache);raise AssertionError('stale cache accepted')
    except ValueError:pass
    # Restore usable source and archive after rejection testing.
    tool.write_atomic(path,encode(im['width'],im['height'],pixels,im['palette']));tool.pack(source,archive)
    cache_scope.cleanup()
    # Source admission errors must be actionable before native loading.
    saved=path.read_bytes();bad_source=0
    for label,data in [('dimensions',encode(1,1,b'\1',im['palette'])),
                       ('transparency',encode(im['width'],im['height'],pixels,im['palette'],True)),
                       ('palette',encode(im['width'],im['height'],pixels,list(reversed(im['palette']))))]:
        try:
            tool.write_atomic(path,data)
            try:graphics.compile_overrides(source,rom,tool);raise AssertionError(label+' accepted')
            except ValueError:bad_source+=1
        finally:tool.write_atomic(path,saved)
    bad_manifest=dict(m,graphics={'sky/unknown':m['graphics']['sky/egypt']});tool.save_manifest(source,bad_manifest)
    try:
        try:graphics.compile_overrides(source,rom,tool);raise AssertionError('unknown target accepted')
        except ValueError:bad_source+=1
    finally:tool.save_manifest(source,m)
    try:tool.manifest(source,graph=True);raise AssertionError('linked graphics accepted')
    except ValueError:bad_source+=1
    try:runtime_mod.package(entries,'graphics','graphics-test','0.1.0','Graphics Test',tool,version=1);raise AssertionError('v1 graphics accepted')
    except ValueError:bad_source+=1
    tool.save_manifest(source,dict(m,graphics={'sky/egypt':'missing.png'}))
    try:assert tool.validate(source)['errors'];bad_source+=1
    finally:tool.save_manifest(source,m)
    with tempfile.TemporaryDirectory(prefix='graphics-frontend-',dir=work) as temp:
        test=Path(temp);mods=test/'mods';mods.mkdir();(mods/'fixture.gro').write_bytes(archive.read_bytes())
        profile=test/'save.dat';profile.write_bytes(b'normal profile sentinel')
        frontend=subprocess.run([str(ROOT/'build/native-windows/Release/ssa_graphics_frontend_win32_check.exe'),str(rom),str(mods),str(profile)],capture_output=True,text=True,env=dict(os.environ,SSA_PYTHON=sys.executable),timeout=120)
        print(frontend.stdout,end='');print(frontend.stderr,end='');frontend.check_returncode();assert profile.read_bytes()==b'normal profile sentinel'
    evidence=dict(result='pass',catalog_count=len(catalog),native=result.stdout.strip(),all_targets_native=all_result.stdout.strip(),frontend=frontend.stdout.strip(),malformed_packages=len(bad),invalid_sources_rejected=bad_source,cache_changes=True,stale_cache_rejected=True,normal_profile_unchanged=True,rom_sha1=hashlib.sha1(rom.read_bytes()).hexdigest())
    (ROOT/'analysis/graphics-overrides-validation.json').write_text(json.dumps(evidence,indent=2)+'\n')
if __name__=='__main__':main()
