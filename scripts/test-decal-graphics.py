"""Real decal source compilation and adversarial native package admission."""
from pathlib import Path
import sys,json,struct,subprocess,tempfile,zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'editors/slade-ssa/backend'))
import ssa_tool as tool,base_graphics as graphics,decal_graphics as decals,runtime_mod
from png_profile import encode

def main():
    rom=ROOT/'orig/SSA.gba';exe=ROOT/'build/native-windows/Release'
    with tempfile.TemporaryDirectory(prefix='decal-test-',dir=ROOT/'build') as folder:
        work=Path(folder);raw=work/'defaults.bin'
        subprocess.run([str(exe/'ssa_decal_assets_check.exe'),str(raw)],check=True)
        assert raw.read_bytes()==zlib.decompress((ROOT/'editors/slade-ssa/backend/decal_defaults.bin.z').read_bytes())
        source=work/'source';tool.init(source,'decal-test');graphics.declare_palettes(source,rom.read_bytes(),tool);m=tool.manifest(source);m['graphics']={}
        cat=decals.catalog()
        assert len(cat)==9 and all(f'decal/stains-{i}' in cat for i in range(4))
        assert not any(key.startswith(('decal/floor/stains-','decal/ceiling/stains-')) for key in cat)
        for key,im in cat.items():
            pixels=bytearray(im['pixels']);at=128 if im['a']<8 else 0;pixels[at]=0 if pixels[at] else 1
            path='graphics/'+key+'.png';tool.write_atomic(source/path,encode(im['width'],im['height'],pixels,im['palette'],True));m['graphics'][key]=path
        tool.save_manifest(source,m);entries=graphics.compile_overrides(source,rom,tool)
        assert entries['graphics.bin'][:8]==b'SSAGFX03'
        def package(data,name,strip=False):
            files=runtime_mod.package(dict(entries,**{'graphics.bin':data}),'graphics','decal-test','0.1.0','Decal test',tool)
            if strip:
                manifest=json.loads(files['mod.json']);manifest['requiredCapabilities']=['original-graphics-v1'];files['mod.json']=tool.dump(manifest)
            path=work/(name+'.zip');tool.write_zip(path,files);return path
        raw=entries['graphics.bin'];valid=package(raw,'valid');bad=[]
        for name,at,value in [('ink',64+128,2),('empty-tile',64,1),('padding',64+384*512+384,1),('target',50,13),('subtarget',52,1),('dimension',54,1)]:
            modified=bytearray(raw);modified[at]=value;bad.append(package(bytes(modified),name))
        bad.append(package(raw,'missing-capability',True))
        bad.append(package(b'SSAGFX01'+raw[8:],'legacy-header'))
        # The old49-cell source and compiled sheets select exactly the15 broad
        # pieces, including every inner corner. Retired pieces cannot reappear.
        legacy_records=[];source_bytes={}
        for key,im in cat.items():
            compact=bytearray(im['pixels']);at=128 if im['a']<8 else 0;compact[at]=0 if compact[at] else 1
            w,h=im['width'],im['height'];pixels=compact
            if im['a']<8:
                w=h=896;pixels=bytearray(w*h)
                for cell,old in enumerate(decals.LEGACY_STAIN_CELLS):
                    for y in range(128):
                        dest=(old//7*128+y)*896+old%7*128;src=(cell//4*128+y)*512+cell%4*128
                        pixels[dest:dest+128]=compact[src:src+128]
                pixels[128:256]=b'\1'*128  # obsolete isolated tile
            source_bytes[key]=encode(w,h,pixels,im['palette'],True)
            tool.write_atomic(source/m['graphics'][key],source_bytes[key])
            legacy_records.append(struct.pack('<6HI',5,im['a'],0,w,h,0,len(pixels))+pixels)
        legacy_raw=b'SSAGFX02'+raw[8:48]+b''.join(legacy_records)
        legacy=package(legacy_raw,'legacy-grid')
        bad.append(package(b'SSAGFX03'+legacy_raw[8:],'new-header-legacy-grid'))
        invalid=bytearray(legacy_raw);invalid[64+128]=2
        bad.append(package(bytes(invalid),'legacy-retired-ink'))
        assert graphics.compile_overrides(source,rom,tool)['graphics.bin']==raw
        assert all((source/m['graphics'][key]).read_bytes()==data for key,data in source_bytes.items())
        saved=dict(m['graphics'])
        for bank in range(4):
            key=f'decal/stains-{bank}';path=m['graphics'].pop(key)
            m['graphics'][f'decal/ceiling/stains-{bank}']=path
        tool.save_manifest(source,m)
        assert graphics.compile_overrides(source,rom,tool)['graphics.bin']==raw
        for bank in range(4):
            key=f'decal/stains-{bank}'
            im=cat[key];other=f'legacy-ceiling-{bank}.png'
            # Ceiling aliases deliberately disagree; old floor spelling wins.
            tool.write_atomic(source/other,encode(512,512,im['pixels'],im['palette'],True))
            m['graphics'][f'decal/ceiling/stains-{bank}']=other
            m['graphics'][f'decal/floor/stains-{bank}']=saved[key]
        tool.save_manifest(source,m)
        assert graphics.compile_overrides(source,rom,tool)['graphics.bin']==raw
        for bank in range(4):
            key=f'decal/stains-{bank}'
            m['graphics'][key]=saved[key]
            m['graphics'][f'decal/floor/stains-{bank}']=f'legacy-ceiling-{bank}.png'
        tool.save_manifest(source,m)
        assert graphics.compile_overrides(source,rom,tool)['graphics.bin']==raw
        m['graphics']=saved;tool.save_manifest(source,m)
        legacy_result=subprocess.run([str(exe/'ssa_graphics_overrides_check.exe'),str(rom),str(legacy)],capture_output=True,text=True,check=True)
        print(legacy_result.stdout,end='')
        fallback=bytearray(legacy_raw);at=48
        for _ in range(len(cat)):
            id=struct.unpack_from('<H',fallback,at+2)[0]
            if id<4:struct.pack_into('<H',fallback,at+2,id+4)
            at+=16+struct.unpack_from('<I',fallback,at+12)[0]
        fallback_path=package(bytes(fallback),'legacy-ceiling-only')
        subprocess.run([str(exe/'ssa_graphics_overrides_check.exe'),str(rom),str(fallback_path)],check=True)
        # Legacy16-row edge tiles expand to32 rows, in source and native input.
        edge_records=[];at=48
        for _ in range(len(cat)):
            kind,id,b,w,h,reserved,size=struct.unpack_from('<6HI',raw,at)
            pixels=raw[at+16:at+16+size];at+=16+size
            if id in (8,9):
                pixels=b''.join(pixels[y*256:(y+1)*256] for y in range(0,256,2));h=128
                key='decal/'+('floor' if id==8 else 'ceiling')+'/edges';im=cat[key]
                encoded=encode(w,h,pixels,im['palette'],True)
                tool.write_atomic(source/m['graphics'][key],encoded)
                normalized=decals.normalize_source(im,dict(width=w,height=h,pixels=pixels))
                assert normalized['height']==256
                for row in range(256):
                    assert normalized['pixels'][row*256:(row+1)*256]==pixels[row//2*256:(row//2+1)*256]
            edge_records.append(struct.pack('<6HI',kind,id,b,w,h,reserved,len(pixels))+pixels)
        assert graphics.compile_overrides(source,rom,tool)['graphics.bin'][:8]==b'SSAGFX03'
        edge_path=package(raw[:48]+b''.join(edge_records),'legacy-edge-depth')
        subprocess.run([str(exe/'ssa_graphics_overrides_check.exe'),str(rom),str(edge_path)],check=True)
        # Source rejects the same undefined inks before package creation.
        key='decal/stains-0';im=cat[key];pixels=bytearray(im['pixels']);pixels[128]=2
        tool.write_atomic(source/m['graphics'][key],encode(im['width'],im['height'],pixels,im['palette'],True))
        try:graphics.compile_overrides(source,rom,tool);raise AssertionError('undefined ink admitted')
        except ValueError as error:assert 'undefined semantic ink' in str(error)
        result=subprocess.run([str(exe/'ssa_graphics_overrides_check.exe'),str(rom),str(valid),*map(str,bad)],capture_output=True,text=True,check=True)
        print(result.stdout,end='')
        report=dict(result='pass',sheets=len(cat),rejectedPackages=len(bad),undefinedSourceInkRejected=True,
                    bundledDefaultsMatchNative=True,native=result.stdout.strip(),stainTiles=15,sharedFloorCeiling=True,legacySourceAliasPrecedence=True,
                    legacySourceConvertedWithoutModification=True,legacyEdgeDepthConverted=True,legacyNative=legacy_result.stdout.strip())
        (ROOT/'analysis/decal-graphics-validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
