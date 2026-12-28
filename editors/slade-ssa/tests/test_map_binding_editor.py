"""Map family/profile conversion must preserve source data and compile explicitly."""
import struct,sys,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import entry_editor as editor,ssa_tool as tool,map_compiler,map_source
from sprite_editor import source_files
from png_profile import encode
import test_entry_editor as base


class MapBindingEditorTests(unittest.TestCase):
    setUp=base.EntryEditorTests.setUp
    open=base.EntryEditorTests.open
    save=base.EntryEditorTests.save
    field=base.EntryEditorTests.field

    def update(self,rel,**values):
        path=self.root/rel;obj=tool.read_json(path);obj.update(values);tool.write_atomic(path,tool.dump(obj))
    def changed(self,source=None,profile=None):
        state=self.open(source=source);self.field(state,'family','campaign:family/next')
        if profile:self.field(state,'spatialProfile',profile)
        return state
    def compile(self):return map_compiler._compile_map(self.root,'campaign:map/first',tool,campaign=True)

    def test_family_switch_folder_gro_compiled_pixels_and_sparse_loadout(self):
        rel='definitions/map/first.map.json';self.update(rel,gameplay={'loadout':{'weapons':[3],'selected':3,'ammo':{'3':1}}})
        baseline=self.compile();packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,check=True);self.assertEqual(before,source_files(source))
            self.save(state,source);after=source_files(source)
            self.assertEqual(set(before),set(after));self.assertEqual({k for k in before if before[k]!=after[k]},{rel})
            expected=tool.parse_json(before[rel].decode());expected['family']='campaign:family/next'
            self.assertEqual(tool.parse_json(after[rel].decode()),expected)
            self.assertEqual(state['tables'],self.open(source=source)['tables'])
        compiled=self.compile();self.assertEqual(compiled['map.wod'],baseline['map.wod'])
        self.assertEqual(compiled['scene.bin'][52:564],baseline['scene.bin'][52:564])
        self.assertEqual(compiled['scene.bin'][580:580+4096],bytes([17])*4096)
        self.assertNotEqual(compiled['scene.bin'][580:580+4096],baseline['scene.bin'][580:580+4096])

    def test_explicit_profile_conversion_roundtrip_and_gameplay_requirement(self):
        state=self.changed(profile='sector-tree');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'gameplay'):self.save(state)
        self.assertEqual(before,source_files(self.root))
        self.update(state['path'],gameplay={'title':'Profile test'});baseline=self.compile();source=(self.root/'maps/first.udmf').read_bytes()
        state=self.open();self.field(state,'spatialProfile','sector-tree');self.save(state)
        compiled=self.compile();self.assertEqual(struct.unpack_from('<H',compiled['map.wod'],12)[0],2)
        self.assertEqual(struct.unpack_from('<H',compiled['scene.bin'],50)[0]&0x2060,0x2020)
        self.assertEqual(source,(self.root/'maps/first.udmf').read_bytes())
        state=self.open();self.field(state,'spatialProfile','bsp');self.save(state);self.assertEqual(baseline,self.compile())

    def test_readonly_fields_invalid_profile_and_reference_types(self):
        for key,value in [('palette','campaign:palette/other'),('sourceMap','maps/second.udmf'),('spatialProfile','mesh'),('family','campaign:sky/panorama'),('family','campaign:family/missing')]:
            state=self.open();self.field(state,key,value);before=source_files(self.root)
            with self.subTest(key=key),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(before,source_files(self.root))

    def test_family_palette_is_fixed_even_when_images_use_map_palette(self):
        tool.add(self.root,'palette','other');path='definitions/palette/other.palette.json'
        colors=tool.read_json(self.root/path)['colors'];colors[1]^=1;self.update(path,colors=colors)
        self.update('definitions/family/next.family.json',editor={'palette':'campaign:palette/other'})
        with self.assertRaisesRegex(ValueError,'palette'):self.save(self.changed())
        colors=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors'];self.update(path,colors=colors)
        self.save(self.changed()) # Different palette ID, exactly identical indices/colors.

    def test_alias_shape_case_duplicates_missing_walls_and_switch_states(self):
        path='definitions/family/next.family.json'
        for aliases in ({},{'SSAWALL':'campaign:material/next','ssawall':'campaign:material/next'},{'SSAWALL':'campaign:palette/main'},{'BAD NAME':'campaign:material/next'}):
            self.update(path,aliases=aliases);before=source_files(self.root)
            with self.subTest(aliases=aliases),self.assertRaises(ValueError):self.save(self.changed())
            self.assertEqual(before,source_files(self.root))
        self.update(path,aliases={'SSAWALL':'campaign:material/next'})
        self.update('definitions/map/first.map.json',gameplay={'switches':[{'id':'gate','line':0,'onTexture':'ON','movers':[]}]})
        with self.assertRaisesRegex(ValueError,'alias'):self.save(self.changed())

    def test_texture_dimensions_and_binary_opacity_follow_selected_profile(self):
        palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        for size,masked in ((256,False),(64,True)):
            tool.write_atomic(self.root/'images/wall-next.png',encode(size,size,bytes([17])*(size*size),palette,masked))
            with self.subTest(size=size,masked=masked),self.assertRaises(ValueError):self.save(self.changed())

    def test_wide_to_bsp_downgrade_rejected_without_geometry_changes(self):
        rel='maps/first.udmf';source=map_source.parse(map_source.read_source((self.root/rel).read_bytes()))
        for value in source['vertex']+source['thing']:value['x']+=10000
        from map_fixtures import text
        tool.write_atomic(self.root/rel,map_source.encode_source(text({k:source[k] for k in map_source.KINDS})))
        self.update('definitions/map/first.map.json',spatialProfile='sector-tree',gameplay={'title':'Wide'})
        self.compile();state=self.open();self.field(state,'spatialProfile','bsp');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'bounds'):self.save(state)
        self.assertEqual(before,source_files(self.root))

    def test_linked_changes_rejected_noop_sparse_profile_preserved(self):
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj.pop('spatialProfile');tool.write_atomic(path,tool.dump(obj))
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))
        manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'basepack','release':'0.1.0'}];tool.write_atomic(self.root/'mod.json',tool.dump(manifest))
        before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'resolve linked'):self.save(self.changed())
        self.assertEqual(before,source_files(self.root))

    def test_directional_scenery_cannot_be_downgraded_to_bsp(self):
        from sprite_fixtures import populate
        _,_,sprite=populate(self.root,tool)
        sprite.update(directions=8,frames=[dict(sprite['frames'][0],name=f'd{i}') for i in range(8)])
        tool.write_atomic(self.root/'definitions/sprite/prop.sprite.json',tool.dump(sprite))
        self.update('definitions/map/first.map.json',exits={},spatialProfile='sector-tree',gameplay={'title':'Scenery'})
        self.assertIn(b'SSADECO1',self.compile()['scene.bin'])
        state=self.open();self.field(state,'spatialProfile','bsp');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'decorations require a sector tree'):self.save(state)
        self.assertEqual(before,source_files(self.root))

    def test_private_protocol_upgrade_stale_and_atomic_failures(self):
        state=self.changed();data=editor.pack(state)
        with self.assertRaises(ValueError):editor.unpack(b'SSAEED01'+data[8:])
        (self.root/'notes.txt').write_text('changed')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.changed(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))


if __name__=='__main__':unittest.main()
