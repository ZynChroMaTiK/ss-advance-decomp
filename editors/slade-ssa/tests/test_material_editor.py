import copy,io,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import material_editor as editor,ssa_tool as tool,map_compiler
from sprite_editor import source_files
from png_profile import encode,decode


class MaterialEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source'
        tool.init(self.root,'materials');tool.new_map(self.root,'first')
        self.path='definitions/material/wall.material.json';self.palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        self.image('images/wall.png',64,64,bytes([5])*4096);self.image('images/next.png',64,64,bytes([7])*4096)
        self.image('images/layer.png',4,4,bytes([0,9,0,11])*4,True)
        self.preview=self.work/'preview.zip';self.request=self.work/'state.bin'
    def image(self,path,w,h,pixels,mask=False,palette=None):tool.write_atomic(self.root/path,encode(w,h,pixels,palette or self.palette,mask))
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.preview,tool)
        with zipfile.ZipFile(self.preview) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,preview=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,self.preview if preview else None)
    def changed(self):
        state=self.open();state['image']='images/next.png'
        return state

    def test_preview_and_save_match_native_compiler_and_resources(self):
        obj=tool.read_json(self.root/'definitions/map/first.map.json');obj['gameplay']={'title':'Material editor'};tool.write_atomic(self.root/'definitions/map/first.map.json',tool.dump(obj))
        state=self.changed();before=source_files(self.root);self.save(state,preview=True)
        self.assertEqual(source_files(self.root),before)
        with zipfile.ZipFile(self.preview) as archive:
            self.assertEqual(archive.namelist(),['00.png'])
            image=decode(archive.read('00.png'),self.palette)
        self.assertEqual(image['pixels'],bytes([7])*4096)
        self.save(state);after=source_files(self.root)
        for name in before:
            if name not in (self.path,'resources/textures/SSAWALL.png'):self.assertEqual(after[name],before[name],name)
        self.assertEqual(decode(after['resources/textures/SSAWALL.png'],self.palette),image)
        scene=map_compiler.compile_map(self.root,'materials:map/first',tool)['scene.bin']
        self.assertNotIn(b'SSATEXA1',scene)
        self.assertIn(image['pixels'],scene)

    def test_gro_roundtrip_and_remove_optional_features(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed);state=self.open(packed)
        state['image']='images/next.png'
        self.save(state,packed)
        self.assertEqual(self.open(packed)['image'],'images/next.png')
        with zipfile.ZipFile(packed) as archive:
            obj=tool.parse_json(archive.read(self.path).decode());self.assertNotIn('animation',obj);self.assertNotIn('layers',obj)
        restored=self.work/'restored';tool.unpack(packed,restored);self.assertNotIn(b'SSATEXA1',map_compiler.compile_map(restored,'materials:map/first',tool)['scene.bin'])

    def test_masked_static_image(self):
        self.image('images/fence.png',64,64,bytes(4096),True);self.image('images/erase.png',1,1,b'\0')
        state=self.open();state.update(image='images/fence.png',masked=True)
        self.save(state,preview=True)
        with zipfile.ZipFile(self.preview) as archive:image=decode(archive.read('00.png'))
        self.assertTrue(image['masked']);self.assertEqual(image['pixels'][64:67],bytes(3))

    def test_malformed_requests_do_not_mutate_source(self):
        state=self.open();before=source_files(self.root)
        changes=[lambda s:s.update(image='../escape.png'),lambda s:s.update(masked=True),
                 lambda s:s.update(frames=[dict(image=state['image'],ticks=3)]),
                 lambda s:s.update(frames=[dict(image='images/next.png',ticks=3)]*2),
                 lambda s:s.update(layers=[dict(image='images/layer.png',x=512,y=512)]),
                 lambda s:s.update(layers=[dict(image='images/layer.png',x=True,y=0)]),
                 lambda s:s.update(frames=[dict(image=state['image'],ticks=0)]*2),
                 lambda s:s.update(frames=[dict(image=state['image'],ticks=6)]*33)]
        for change in changes:
            bad=copy.deepcopy(state);change(bad)
            with self.subTest(case=changes.index(change)),self.assertRaises(ValueError):self.save(bad)
            self.assertEqual(source_files(self.root),before)

    def test_palette_domain_cannot_change(self):
        colors=list(self.palette);colors[1]^=1;self.image('images/wrong.png',64,64,bytes([5])*4096,palette=colors)
        state=self.open();state['image']='images/wrong.png'
        with self.assertRaises(ValueError):self.save(state)
        state=self.open();state['layers']=[dict(image='images/wrong.png',x=0,y=0)]
        with self.assertRaises(ValueError):self.save(state)

    def test_stale_source_and_original_replacement_animation_rejected(self):
        state=self.changed();(self.root/'notes.txt').write_text('external edit');before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        self.assertEqual(source_files(self.root),before)
        m=tool.manifest(self.root);m['overrides']={'base:material/egypt/000':'materials:material/wall'};tool.save_manifest(self.root,m)
        state=self.changed();state['frames']=[]
        with self.assertRaises(ValueError):self.save(state)

    def test_ipc_bounds_truncation_and_unknown_fields(self):
        data=editor.pack(self.open())
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        self.assertEqual(editor.pack(editor.unpack(data)),data)
        state=self.open();state['layers']=[dict(image='images/layer.png',x=0,y=0,alpha=0.5)]
        with self.assertRaises(ValueError):editor.pack(state)
        obj=tool.read_json(self.root/self.path);obj['animation']={'frames':[],'loop':True,'events':[]};tool.write_atomic(self.root/self.path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'migrate legacy'):self.open()

    def test_invalid_dimensions_and_animation_budget(self):
        self.image('images/small.png',16,16,bytes([2])*256);state=self.open();state['image']='images/small.png'
        with self.assertRaisesRegex(ValueError,'dimensions'):self.save(state)
        self.image('images/wide.png',512,512,bytes([2])*512*512);state=self.open();state['image']='images/wide.png';state['frames']=[dict(image=state['image'],ticks=6)]*32
        with self.assertRaisesRegex(ValueError,'invalid material editor'):self.save(state)

    def test_failed_resource_write_rolls_back_material(self):
        state=self.changed();before=source_files(self.root);original=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path).name=='SSAWALL.png' and not failed:failed=True;raise OSError('injected write failure')
            return original(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):self.save(state)
        self.assertEqual(source_files(self.root),before)

    def test_repair_missing_reference_and_empty_draft(self):
        for image in ('images/missing.png',''):
            obj=tool.read_json(self.root/self.path);obj['image']=image;tool.write_atomic(self.root/self.path,tool.dump(obj))
            state=self.open();state['image']='images/wall.png';self.save(state)
            self.assertEqual(tool.read_json(self.root/self.path)['image'],'images/wall.png')

    def test_linked_custom_override_static(self):
        m=tool.read_json(self.root/'mod.json');m['dependencies']=[{'id':'campaign','release':'0.1.0'}]
        m['requiredCapabilities']=['indexed-world-v1'];m['overrides']={'campaign:material/wall':'materials:material/wall'}
        tool.write_atomic(self.root/'mod.json',tool.dump(m));self.save(self.changed())
        self.assertNotIn('animation',tool.read_json(self.root/self.path))
        self.assertEqual(tool.read_json(self.root/'mod.json'),m)


if __name__=='__main__':unittest.main()
