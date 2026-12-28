import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import atlas_editor as editor,ssa_tool as tool,sprite_editor,map_compiler
from png_profile import encode,decode
from sprite_fixtures import populate


def fixture(root):
    tool.init(root,'props');tool.new_map(root,'first');populate(root,tool)
    path=root/'definitions/object/prop.object.json';obj=tool.read_json(path);obj['collision']={'shape':'cylinder','radius':24,'height':64};tool.write_atomic(path,tool.dump(obj))
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    pixels=bytes(17 if 4<=x<28 and 2<=y<32 else 0 for y in range(32) for x in range(32))
    tool.write_atomic(root/'images/next.png',encode(32,32,pixels,palette,True));return palette


class AtlasEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source';self.palette=fixture(self.root)
        self.path='definitions/sprite/prop.sprite.json';self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def changed(self,source=None):
        state=self.open(source);state['tables']['fields'][0][1]='images/next.png';return state
    def save(self,state,source=None,check=False,output=None):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check,output)
    def write(self,rel,**values):
        path=self.root/rel;obj=tool.read_json(path);obj.update(values);tool.write_atomic(path,tool.dump(obj))
    def normalized(self):
        sprite_editor.inspect(self.root,'definitions/object/prop.object.json',self.model,tool)
        with zipfile.ZipFile(self.model) as archive:state=sprite_editor.unpack_state(archive.read('state.bin'))
        self.request.write_bytes(sprite_editor.pack_state(state));sprite_editor.apply(self.root,self.request,tool)

    def test_folder_gro_selector_preview_compile_and_preservation(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed);baseline=map_compiler.compile_map(self.root,'props:map/first',tool)
        for source in (self.root,packed):
            before=editor.source_files(source);state=self.changed(source);self.save(state,source,True);preview=self.work/'preview.zip';self.save(state,source,output=preview)
            self.assertEqual(before,editor.source_files(source))
            with zipfile.ZipFile(preview) as archive:self.assertEqual(decode(archive.read('preview.png')),decode(before['images/next.png']))
            self.save(state,source);after=editor.source_files(source);self.assertEqual(set(before),set(after))
            self.assertEqual({k for k in before if before[k]!=after[k]},{self.path})
            old=tool.parse_json(before[self.path].decode());self.assertEqual(tool.parse_json(after[self.path].decode()),dict(old,image='images/next.png'))
            self.assertEqual(self.open(source)['tables'],state['tables'])
        compiled=map_compiler.compile_map(self.root,'props:map/first',tool);self.assertEqual(baseline['map.wod'],compiled['map.wod']);self.assertNotEqual(baseline['scene.bin'],compiled['scene.bin'])

    def test_empty_sprite_setup_without_json_edits_and_noop_bytes(self):
        tool.add(self.root,'sprite','draft');self.path='definitions/sprite/draft.sprite.json'
        self.save(self.changed());obj=tool.read_json(self.root/self.path)
        self.assertEqual(obj['worldSize'],[64,64]);self.assertEqual(obj['frames'],tool.definition('sprite','props','draft')['frames'])
        before=editor.source_files(self.root);self.save(self.open());self.assertEqual(before,editor.source_files(self.root))

    def test_owned_canvas_replacement_and_later_timeline_preserve_source(self):
        self.normalized();before=editor.source_files(self.root);target='images/scenery/prop.png';self.save(self.changed());after=editor.source_files(self.root)
        self.assertEqual({k for k in before if before[k]!=after[k]},{self.path,target});self.assertEqual(after[target],before['images/next.png'])
        obj=tool.read_json(self.root/self.path);self.assertEqual(obj['image'],target);self.assertEqual(obj['editor']['scenerySourceImage'],'images/next.png')
        self.normalized();self.assertEqual(decode((self.root/target).read_bytes())['pixels'],decode(before['images/next.png'])['pixels'])
        self.assertEqual((self.root/'images/prop.png').read_bytes(),before['images/prop.png']);self.assertEqual((self.root/'definitions/object/prop.object.json').read_bytes(),before['definitions/object/prop.object.json'])

    def test_owned_canvas_shared_nested_references_and_foreign_ownership(self):
        self.normalized();tool.add(self.root,'material','layer');target='images/scenery/prop.png'
        self.write('definitions/material/layer.material.json',image=target);before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'shared'):self.save(self.changed())
        self.assertEqual(before,editor.source_files(self.root))
        tool.add(self.root,'sprite','other');self.write('definitions/sprite/other.sprite.json',image='images/next.png',editor={'sceneryCanvas':'images/next.png'})
        with self.assertRaisesRegex(ValueError,'another sprite'):self.save(self.changed())

    def test_gameplay_sprite_and_animation_consumers_are_rejected(self):
        tool.add(self.root,'enemy','guard');self.write('definitions/enemy/guard.enemy.json',sprite='props:sprite/prop')
        with self.assertRaisesRegex(ValueError,'gameplay actor'):self.open()
        self.write('definitions/enemy/guard.enemy.json',sprite='',animation='props:animation/idle')
        tool.add(self.root,'animation','idle');self.write('definitions/animation/idle.animation.json',sprite='props:sprite/prop')
        with self.assertRaisesRegex(ValueError,'gameplay actor'):self.open()

    def test_directional_animated_layout_and_timeline_are_preserved(self):
        tool.add(self.root,'animation','idle');self.write('definitions/object/prop.object.json',animation='props:animation/idle')
        frames=[{'name':f'd{d}f{f}','rect':[d*32,f*32,32,32],'pivot':[16,32]} for d in range(8) for f in range(2)]
        self.write(self.path,frames=frames,directions=8)
        self.write('definitions/animation/idle.animation.json',sprite='props:sprite/prop',sequences={'idle':{'frames':[{'frame':'d0f0','ticks':3},{'frame':'d0f1','ticks':5}],'loop':True}})
        self.write('definitions/map/first.map.json',spatialProfile='sector-tree',gameplay={'title':'Atlas animation'})
        tool.write_atomic(self.root/'images/next.png',encode(256,64,bytes([17])*(256*64),self.palette,True))
        before=editor.source_files(self.root);self.save(self.changed());after=editor.source_files(self.root)
        self.assertEqual({k for k in before if before[k]!=after[k]},{self.path});self.assertEqual(tool.read_json(self.root/self.path)['frames'],frames)
        self.assertIn(b'SSADECO1',map_compiler.compile_map(self.root,'props:map/first',tool)['scene.bin'])
        self.write('definitions/animation/idle.animation.json',sequences={'idle':{'frames':[{'frame':'missing','ticks':3}],'loop':True}})
        with self.assertRaises(ValueError):self.save(self.open())

    def test_fixed_palette_used_and_unplaced_fallback(self):
        wrong=list(self.palette);wrong[17]^=1;tool.write_atomic(self.root/'images/wrong.png',encode(32,32,bytes([17])*1024,wrong,True))
        state=self.open();state['tables']['fields'][0][1]='images/wrong.png'
        with self.assertRaisesRegex(ValueError,'palette'):self.save(state)
        tool.add(self.root,'sprite','draft');self.path='definitions/sprite/draft.sprite.json';state=self.open();state['tables']['fields'][0][1]='images/wrong.png'
        with self.assertRaisesRegex(ValueError,'palette'):self.save(state)
        self.write(self.path,image='images/wrong.png');self.save(self.open()) # Valid unplaced image retains its exact palette.
        state=self.changed()
        with self.assertRaisesRegex(ValueError,'palette'):self.save(state)

    def test_image_paths_masks_empty_crops_and_profile_limits(self):
        for path in ('../outside.png','resources/textures/SSAWALL.png','mod.json','images/missing.png'):
            state=self.open();state['tables']['fields'][0][1]=path
            with self.subTest(path=path),self.assertRaises((ValueError,FileNotFoundError)):self.save(state)
        for size,masked,pixel in ((32,False,17),(32,True,0),(16,True,17)):
            tool.write_atomic(self.root/'images/next.png',encode(size,size,bytes([pixel])*(size*size),self.palette,masked))
            with self.subTest(size=size,masked=masked,pixel=pixel),self.assertRaises(ValueError):self.save(self.changed())
        tool.write_atomic(self.root/'images/next.png',encode(256,256,bytes([17])*65536,self.palette,True))
        self.write(self.path,frames=[{'name':'idle','rect':[0,0,256,256],'pivot':[128,256]}]);before=editor.source_files(self.root)
        with self.assertRaises(ValueError):self.save(self.changed())
        self.assertEqual(before,editor.source_files(self.root))

    def test_stale_ipc_output_and_publication_recheck(self):
        state=self.changed();data=editor.pack(state)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        bad=copy.deepcopy(state);bad['tables']['fields'].append(['extra',''])
        with self.assertRaises(ValueError):editor.pack(bad)
        with self.assertRaisesRegex(ValueError,'outside'):self.save(state,output=self.root/'preview.zip')
        (self.root/'notes.txt').write_text('external')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();before=editor.source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)

    def test_shared_map_palette_conflict_and_decoded_atlas_budget(self):
        tool.new_map(self.root,'second');tool.add(self.root,'palette','other')
        wrong=list(self.palette);wrong[17]^=1;self.write('definitions/palette/other.palette.json',colors=wrong)
        self.write('definitions/map/second.map.json',sourceMap='maps/first.udmf',palette='props:palette/other')
        before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'same fixed palette'):self.save(self.changed())
        self.assertEqual(before,editor.source_files(self.root))
        self.write('definitions/map/second.map.json',palette='props:palette/main')
        tool.write_atomic(self.root/'images/next.png',encode(3072,2049,bytes([17])*(3072*2049),self.palette,True))
        before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'6 MiB'):self.save(self.changed())
        self.assertEqual(before,editor.source_files(self.root))

    def test_owned_canvas_mid_publication_failure_rolls_back_and_gro_failure(self):
        self.normalized();state=self.changed();before=editor.source_files(self.root);write=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path)==self.root/self.path and not failed:
                failed=True;self.assertEqual((self.root/'images/scenery/prop.png').read_bytes(),before['images/next.png']);raise OSError('injected')
            return write(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):self.save(state)
        self.assertTrue(failed);self.assertEqual(before,editor.source_files(self.root))
        packed=self.work/'source.gro';tool.pack(self.root,packed);state=self.changed(packed);before=editor.source_files(packed)
        with patch.object(tool,'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):self.save(state,packed)
        self.assertEqual(before,editor.source_files(packed))


if __name__=='__main__':unittest.main()
