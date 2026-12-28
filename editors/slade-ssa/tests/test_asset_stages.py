"""Content-keyed asset stages reuse work without weakening consumer admission."""
import hashlib,io,json,struct,sys,tempfile,unittest,warnings,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import asset_cache as cache,ssa_tool as tool,source_mod,png_profile as png
import sound_compiler as sound,xm_profile as xm,base_graphics as graphics
import map_compiler,map_source
from test_xm import module
from test_sounds import wav
from texture_fixtures import ROM

class AssetStages(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.root=Path(tmp.name)
        self.palette=list(range(256));self.pixels=bytes(range(256))*4
        self.png=png.encode(32,32,self.pixels,self.palette,True)
    def session(self,compiler='test-compiler'):
        return cache.session(self.root,compiler,tool,source_mod.locked)
    def test_image_palette_and_source_bytes_are_keyed_and_results_owned(self):
        expected=png.decode(self.png,self.palette)
        with self.session() as state:
            self.assertEqual(png.decode(self.png,self.palette),expected)
            with patch.object(png,'_decode',side_effect=AssertionError('decoded a cache hit')):
                result=png.decode(self.png,self.palette);self.assertEqual(result,expected)
                result['width']=7
                self.assertEqual(png.decode(self.png,self.palette),expected)
            self.assertEqual((state['imageHits'],state['imageMisses']),(2,1))
            with self.assertRaises(ValueError):png.decode(self.png,list(reversed(self.palette)))
            with self.assertRaises(ValueError):png.decode(self.png[:-1],self.palette)
            changed=png.encode(32,32,bytes([5])*1024,self.palette,True)
            self.assertEqual(png.decode(changed,self.palette)['pixels'],bytes([5])*1024)
        with self.session('changed-compiler') as state:
            self.assertEqual(png.decode(self.png,self.palette),expected)
            self.assertEqual(state['imageMisses'],1)
    def test_pcm_and_xm_reuse_and_invalid_edits(self):
        w=wav();m=bytes(module());expected_wave=sound.wave(w);expected_xm=xm.validate(m)
        with self.session() as state:
            self.assertEqual(sound.wave(w),expected_wave);self.assertEqual(xm.validate(m),expected_xm)
            with patch.object(sound,'_wave',side_effect=AssertionError('PCM rebuild')),patch.object(xm,'_validate',side_effect=AssertionError('XM rebuild')):
                self.assertEqual(sound.wave(w),expected_wave);self.assertEqual(xm.validate(m),expected_xm)
            self.assertEqual((state['waveHits'],state['xmHits']),(1,1))
            with self.assertRaises(ValueError):sound.wave(w+b'extra')
            with self.assertRaises(ValueError):xm.validate(m[:-1])
    def test_original_packing_and_sprite_rect_dependencies(self):
        image=png.decode(self.png,self.palette);descriptor=dict(image,layout='columns')
        expected=graphics.payload(descriptor,image['pixels'])
        with self.session() as state:
            self.assertEqual(graphics.payload(descriptor,image['pixels']),expected)
            with patch.object(graphics,'_payload',side_effect=AssertionError('graphics rebuild')):
                self.assertEqual(graphics.payload(descriptor,image['pixels']),expected)
            first=cache.sprite_columns(image,[0,0,8,8]);self.assertEqual(first,cache.sprite_columns(image,[0,0,8,8]))
            second=cache.sprite_columns(image,[8,0,8,8]);self.assertNotEqual(first,second)
            with self.assertRaises(ValueError):cache.sprite_columns(image,[-1,0,8,8])
            self.assertEqual((state['graphicsHits'],state['spriteHits'],state['spriteMisses']),(1,1,2))
            # A layout change is meaningful even for identical source pixels.
            tiled=graphics.payload(dict(image,layout='tiles'),image['pixels'])
            self.assertEqual(tiled,graphics.tile(image['pixels'],32,32));self.assertNotEqual(expected,tiled)
    def test_structurally_corrupt_image_and_audio_records_recompile(self):
        with self.session() as state:
            expected=png.decode(self.png,self.palette);sound.wave(wav());xm.validate(bytes(module()))
            folder=self.root/'.artifacts-v1'
            from bounded_zip import open_zip
            for path in folder.glob('*.bin'):
                data=path.read_bytes()
                with open_zip(data[76:],3,cache.MAX_ARTIFACT) as archive:entries={n:archive.read(n) for n in archive.namelist()}
                if 'image.json' in entries:entries['image.json']=b'{"width":32,"height":32,"masked":2}'
                elif 'format.bin' in entries:entries['format.bin']=struct.pack('<II',48000,0)
                else:entries['info.json']=b'{"channels":100}'
                payload=tool.zip_bytes(entries)
                path.write_bytes(data[:40]+hashlib.sha256(payload).digest()+struct.pack('<I',len(payload))+payload)
            self.assertEqual(png.decode(self.png,self.palette),expected)
            sound.wave(wav());xm.validate(bytes(module()))
            self.assertEqual((state['imageMisses'],state['waveMisses'],state['xmMisses']),(2,2,2))
            self.assertEqual((state['imageHits'],state['waveHits'],state['xmHits']),(0,0,0))
    def test_oversized_artifact_bypasses_storage_and_key_types_do_not_alias(self):
        with self.session() as state,patch.object(cache,'MAX_ARTIFACT',64):
            self.assertEqual(cache.bytes_result('sprite',b'x',lambda:b'y'*65),b'y'*65)
            self.assertFalse(list((self.root/'.artifacts-v1').glob('*.bin')))
        self.assertNotEqual(cache.key_value(b'x'),cache.key_value(['bytes',1,hashlib.sha256(b'x').hexdigest()]))
    def test_duplicate_and_overexpanded_zip_records_recompile(self):
        with self.session() as state:
            build=lambda:b'original'
            cache.bytes_result('graphics',{'target':1},build,8)
            path=next((self.root/'.artifacts-v1').glob('*.bin'));header=path.read_bytes()[:40]
            for items in [[('data.bin',b'changed!'),('data.bin',b'changed!')],[('data.bin',bytes(cache.MAX_ARTIFACT+1))]]:
                out=io.BytesIO()
                with warnings.catch_warnings():
                    warnings.simplefilter('ignore',UserWarning)
                    with zipfile.ZipFile(out,'w',compression=zipfile.ZIP_DEFLATED) as archive:
                        for name,data in items:archive.writestr(name,data)
                payload=out.getvalue();path.write_bytes(header+hashlib.sha256(payload).digest()+struct.pack('<I',len(payload))+payload)
                self.assertEqual(cache.bytes_result('graphics',{'target':1},build,8),b'original')
            self.assertEqual((state['graphicsMisses'],state['graphicsHits']),(3,0))
    def test_map_placement_edit_reuses_sprite_pixels(self):
        from sprite_fixtures import populate
        from map_fixtures import text
        root=self.root/'project';tool.init(root,'props');tool.new_map(root,'first')
        source,_,_=populate(root,tool)
        expected=map_compiler.compile_map(root,'props:map/first',tool)
        with cache.session(self.root/'cache','test',tool,source_mod.locked) as state:
            self.assertEqual(map_compiler.compile_map(root,'props:map/first',tool),expected)
            source['thing'][1]['x']+=16;tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
            changed=map_compiler.compile_map(root,'props:map/first',tool)
            self.assertNotEqual(changed['scene.bin'],expected['scene.bin'])
            self.assertEqual((state['mapMisses'],state['spriteMisses'],state['spriteHits']),(2,1,1))
        self.assertEqual(changed,map_compiler.compile_map(root,'props:map/first',tool))

    def test_presentation_text_edit_reuses_image_conversion(self):
        from presentation_compiler import compile_presentation
        root=self.root/'project';tool.init(root,'panels');manifest=tool.manifest(root)
        pal=tool.read_json(root/manifest['assets'][manifest['editor']['palette']])
        tool.write_atomic(root/'images/story.png',png.encode(128,128,bytes([5])*16384,pal['colors']))
        cut={'format':'ssa.cutscene','overlay':'','skip':'allowed','replay':'normal-entry','palette':pal['id'],'music':'',
             'panels':[{'image':'images/story.png','text':'First panel','durationMs':1000}]}
        campaign={'title':'Story','chapters':[{'event':'intro','cutscene':'panels:cutscene/intro'}]}
        def asset(identity):return cut if identity=='panels:cutscene/intro' else pal
        expected=compile_presentation(root,campaign,['first'],asset,tool)
        with self.session() as state:
            self.assertEqual(compile_presentation(root,campaign,['first'],asset,tool),expected)
            cut['panels'][0]['text']='Edited text'
            changed=compile_presentation(root,campaign,['first'],asset,tool)
            self.assertNotEqual(changed,expected);self.assertEqual(changed[-32768:],expected[-32768:])
            self.assertEqual((state['presentationHits'],state['presentationMisses']),(1,1))
            cut['panels'][0]['durationMs']=0
            with self.assertRaises(ValueError):compile_presentation(root,campaign,['first'],asset,tool)

    def test_generated_palette_previews_validate_without_polluting_cache(self):
        root=self.root/'project';tool.init(root,'proxies')
        with self.session() as state:
            self.assertFalse(tool.validate(root)['errors'])
            self.assertLessEqual(state['imageMisses'],2)
            preview=next((root/'resources/flats').glob('*.png'));preview.write_bytes(b'broken generated preview')
            self.assertTrue(tool.validate(root)['errors'])

    @unittest.skipUnless(ROM.exists(),'local original ROM required')
    def test_prepared_original_targets_rebuild_only_changed_image(self):
        root=self.root/'mod';tool.init(root,'incremental');tool.add(root,'palette','original');manifest=tool.manifest(root)
        assets=graphics.catalog(ROM.read_bytes());targets=['wall/egypt/000/0','wall/egypt/001/0'];manifest['graphics']={}
        pal=root/manifest['assets']['incremental:palette/original'];obj=tool.read_json(pal);obj['colors']=assets[targets[0]]['palette'];tool.write_atomic(pal,tool.dump(obj))
        for i,target in enumerate(targets):
            image=assets[target];pixels=bytearray(image['pixels']);pixels[0]^=1
            path=f'images/replacement-{i}.png';manifest['graphics'][target]=path
            tool.write_atomic(root/path,png.encode(image['width'],image['height'],pixels,image['palette']))
        tool.save_manifest(root,manifest);directory=self.root/'compiled'
        first=source_mod.prepare(root,ROM,directory);self.assertEqual(first['artifacts']['graphicsMisses'],2)
        image=assets[targets[0]];pixels=bytearray(image['pixels']);pixels[0]^=2
        tool.write_atomic(root/manifest['graphics'][targets[0]],png.encode(image['width'],image['height'],pixels,image['palette']))
        changed=source_mod.prepare(root,ROM,directory)
        self.assertEqual((changed['artifacts']['graphicsHits'],changed['artifacts']['graphicsMisses']),(1,1))
        import zipfile
        with zipfile.ZipFile(changed['path']) as archive:
            self.assertEqual(archive.read('content/graphics.bin'),graphics.compile_overrides(root,ROM,tool)['graphics.bin'])
        with patch.object(graphics,'_payload',side_effect=AssertionError('warm rebuild')):
            self.assertTrue(source_mod.prepare(root,ROM,directory)['cacheHit'])

if __name__=='__main__':unittest.main()
