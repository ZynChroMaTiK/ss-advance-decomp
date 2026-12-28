import copy,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import sprite_editor as editor
import ssa_tool as tool
import map_compiler
from catalog import definition
from png_profile import decode
from sprite_fixtures import populate


class SpriteEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'mod'
        tool.init(self.root,'props');tool.new_map(self.root,'first');self.geometry,self.obj,self.sprite=populate(self.root,tool)
        self.path='definitions/object/prop.object.json';self.request=self.work/'request.bin';self.preview=self.work/'preview.zip'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.preview,tool)
        with zipfile.ZipFile(self.preview) as archive:return editor.unpack_state(archive.read('state.bin'))
    def save(self,state,source=None):
        self.request.write_bytes(editor.pack_state(state));return editor.apply(source or self.root,self.request,tool)
    def write(self,obj):tool.write_atomic(self.root/tool.manifest(self.root)['assets'][obj['id']],tool.dump(obj))

    def test_pivot_pixels_collision_and_original_atlas_preserved(self):
        self.obj['collision']={'shape':'cylinder','radius':24,'height':64};self.write(self.obj)
        before=editor.source_files(self.root);state=self.open();state['frames'][0]['pivot']=[14,34];self.save(state)
        after=editor.source_files(self.root);sprite=tool.read_json(self.root/'definitions/sprite/prop.sprite.json')
        self.assertEqual(sprite['worldSize'],[72,68]);self.assertEqual(sprite['frames'][0]['pivot'],[18,34])
        self.assertEqual(before['images/prop.png'],after['images/prop.png']);self.assertEqual(before['maps/first.udmf'],after['maps/first.udmf'])
        self.assertEqual(tool.read_json(self.root/self.path)['collision'],self.obj['collision'])
        original=decode(before['images/prop.png']);image=decode(after[sprite['image']]);self.assertEqual(image['palette'],original['palette'])
        # Every indexed texel keeps its location relative to the authored pivot.
        for y in range(32):
            for x in range(32):self.assertEqual(original['pixels'][y*32+x],image['pixels'][y*36+x+4])
        compiled=map_compiler.compile_map(self.root,'props:map/first',tool);self.assertNotIn(b'SSADECO1',compiled['scene.bin'])
        self.assertFalse(tool.read_json(self.root/self.path)['animation'])
        again=self.open();self.save(again);self.assertEqual(map_compiler.compile_map(self.root,'props:map/first',tool),compiled)

    def test_directional_timeline_order_and_gro_roundtrip(self):
        obj=tool.read_json(self.root/'definitions/map/first.map.json');obj.update(spatialProfile='sector-tree',gameplay={'title':'Timeline test'});self.write(obj)
        state=self.open();base=state['frames'][0]
        state['directions']=8;state['frames']=[dict(copy.deepcopy(base),name=f'd{d}f{f}') for d in range(8) for f in range(2)]
        state['steps']=[[1,3],[0,5],[1,3600]];state['loop']=False
        packed=self.work/'source.gro';tool.pack(self.root,packed);state['digest']=editor.digest(editor.source_files(packed));self.save(state,packed)
        reopened=self.open(packed);self.assertEqual(reopened['directions'],8);self.assertEqual(reopened['steps'],state['steps']);self.assertFalse(reopened['loop'])
        restored=self.work/'restored';tool.unpack(packed,restored);entries=map_compiler.compile_map(restored,'props:map/first',tool)
        scene=entries['scene.bin'];at=scene.index(b'SSADECO1');self.assertEqual(struct.unpack_from('<6H',scene,at+12),(32,32,8,2,3,0))
        self.assertEqual(struct.unpack_from('<6H',scene,at+24),(1,3,0,5,1,3600))

    def test_stale_source_rejected_without_writes(self):
        state=self.open();(self.root/'README.md').write_text('external edit')
        before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        self.assertEqual(editor.source_files(self.root),before)

    def test_invalid_requests_leave_source_intact(self):
        state=self.open();before=editor.source_files(self.root)
        changes=[lambda s:s['frames'][0].update(pivot=[16,10]),lambda s:s['frames'][0].update(rect=[100,0,32,32]),
                 lambda s:s['frames'][0].update(pivot=[513,32]),lambda s:s.update(steps=[[0,0]]),
                 lambda s:s.update(directions=4),lambda s:s.update(steps=[[1,6]]),
                 lambda s:s['frames'].append(copy.deepcopy(s['frames'][0])),lambda s:s['frames'][0].update(name='bad\nname')]
        for change in changes:
            bad=copy.deepcopy(state);change(bad)
            with self.subTest(change=changes.index(change)),self.assertRaises(ValueError):self.save(bad)
            self.assertEqual(editor.source_files(self.root),before)

    def test_binary_limits_truncation_and_trailing_bytes(self):
        data=editor.pack_state(self.open())
        for bad in (b'',data[:39],data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack_state(bad)
        self.assertEqual(editor.pack_state(editor.unpack_state(data)),data)

    def test_shared_gameplay_sprite_and_other_animation_rejected(self):
        state=self.open();m=tool.manifest(self.root);enemy=definition('enemy','props','test');enemy['sprite']=self.sprite['id']
        m['assets'][enemy['id']]='definitions/enemy/test.json';tool.write_atomic(self.root/m['assets'][enemy['id']],tool.dump(enemy));tool.save_manifest(self.root,m)
        with self.assertRaisesRegex(ValueError,'gameplay actor'):self.open()
        enemy['sprite']='';self.write(enemy);anim=definition('animation','props','test');anim['sprite']=self.sprite['id']
        m['assets'][anim['id']]='definitions/animation/test.json';tool.write_atomic(self.root/m['assets'][anim['id']],tool.dump(anim));tool.save_manifest(self.root,m)
        with self.assertRaisesRegex(ValueError,'another animation'):self.open()

    def test_shared_scenery_bindings_and_cancel_no_mutation(self):
        m=tool.manifest(self.root);other=copy.deepcopy(self.obj);other['id']='props:object/other';m['assets'][other['id']]='definitions/object/other.json'
        tool.write_atomic(self.root/m['assets'][other['id']],tool.dump(other));tool.save_manifest(self.root,m)
        before=editor.source_files(self.root);state=self.open();self.assertEqual(editor.source_files(self.root),before)
        state['steps']=[[0,9]];self.save(state);first=tool.read_json(self.root/self.path);other=tool.read_json(self.root/m['assets'][other['id']])
        self.assertEqual(first['animation'],other['animation'])

    def test_padding_bounds_and_generated_path_collision(self):
        state=self.open();state['frames'][0]['pivot']=[512,32]
        with self.assertRaisesRegex(ValueError,'canvas exceeds'):self.save(state)
        tool.write_atomic(self.root/'images/scenery/prop.png',b'foreign image');state=self.open()
        with self.assertRaisesRegex(ValueError,'already exists'):self.save(state)
        self.assertEqual((self.root/'images/scenery/prop.png').read_bytes(),b'foreign image')

    def test_canvas_ownership_and_oversized_state(self):
        target=self.root/'images/scenery/prop.png';tool.write_atomic(target,(self.root/'images/prop.png').read_bytes())
        self.sprite['image']='images/scenery/prop.png';self.write(self.sprite);state=self.open()
        before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'already exists'):self.save(state)
        self.assertEqual(before,editor.source_files(self.root))
        state['frames']*=257
        with self.assertRaisesRegex(ValueError,'state'):editor.pack_state(state)

    def test_case_collision_and_shared_actor_animation_rejected(self):
        tool.write_atomic(self.root/'images/scenery/Prop.png',b'foreign');state=self.open()
        before=editor.source_files(self.root)
        with self.assertRaisesRegex(ValueError,'filename case'):self.save(state)
        self.assertEqual(editor.source_files(self.root),before)
        m=tool.manifest(self.root);anim=definition('animation','props','prop');anim['sprite']=self.sprite['id'];self.obj['animation']=anim['id'];self.write(self.obj)
        enemy=definition('enemy','props','other');enemy['animation']=anim['id'];enemy['sprite']=''
        for kind,value in (('animation',anim),('enemy',enemy)):
            rel=f'definitions/{kind}/other.json';m['assets'][value['id']]=rel;tool.write_atomic(self.root/rel,tool.dump(value))
        tool.save_manifest(self.root,m)
        with self.assertRaisesRegex(ValueError,'gameplay actor'):self.open()

    def test_mid_publication_failure_rolls_back(self):
        state=self.open();before=editor.source_files(self.root);original=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path).name=='prop.sprite.json' and not failed:failed=True;raise OSError('injected write failure')
            return original(path,data)
        self.request.write_bytes(editor.pack_state(state))
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):editor.apply(self.root,self.request,tool)
        self.assertEqual(editor.source_files(self.root),before)


if __name__=='__main__':unittest.main()
