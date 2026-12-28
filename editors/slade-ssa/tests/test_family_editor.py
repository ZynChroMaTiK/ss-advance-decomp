import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import family_editor as editor,ssa_tool as tool,map_compiler,map_source
from sprite_editor import source_files
from png_profile import encode,decode
from map_fixtures import corridor,text


def fixture(root):
    tool.init(root,'families');tool.new_map(root,'first');tool.add(root,'material','next')
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    for name,color in (('wall',5),('next',7)):
        path=root/f'definitions/material/{name}.material.json';obj=tool.read_json(path);obj['image']=f'images/{name}.png'
        tool.write_atomic(path,tool.dump(obj));tool.write_atomic(root/obj['image'],encode(64,64,bytes([color])*4096,palette))
    tool.write_atomic(root/'images/layer.png',encode(4,4,bytes([0,9,0,11])*4,palette,True))
    path=root/'definitions/family/main.family.json';obj=tool.read_json(path);obj['aliases']['OLD']='families:material/wall';tool.write_atomic(path,tool.dump(obj))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(corridor())));tool.refresh_resources(root)
    # User-owned resource outside the family's generated alias list.
    tool.write_atomic(root/'resources/textures/KEEP.png',encode(32,32,bytes([12])*1024,palette))
    return palette


class FamilyEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source';self.palette=fixture(self.root)
        self.path='definitions/family/main.family.json';self.model=self.work/'model.zip';self.request=self.work/'state.bin';self.preview=self.work/'preview.zip'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False,preview=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check,self.preview if preview else None,'families:material/next')
    def change(self,state):
        state['materials']=[['wall','families:material/next'],['accent','families:material/wall']]
        state['aliases']=[['SSAWALL','families:material/next'],['NEW','families:material/next']];return state

    def test_folder_and_gro_rebinding_preview_prune_and_source_preservation(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.change(self.open(source));self.save(state,source,preview=True);self.assertEqual(source_files(source),before)
            with zipfile.ZipFile(self.preview) as archive:image=decode(archive.read('preview.png'),self.palette)
            self.assertEqual(image['pixels'][:4],bytes([7])*4);self.save(state,source);after=source_files(source)
            self.assertNotIn('resources/textures/OLD.png',after);self.assertIn('resources/textures/NEW.png',after)
            for name in before:
                if name not in (self.path,'resources/textures/SSAWALL.png','resources/textures/OLD.png'):self.assertEqual(after[name],before[name],name)
            self.assertEqual(decode(after['resources/textures/SSAWALL.png'],self.palette),image)
            self.assertEqual(self.open(source)['aliases'],state['aliases'])
            with self.assertRaisesRegex(ValueError,'changed since'):self.save(state,source)
        entries=map_compiler.compile_map(self.root,'families:map/first',tool);self.assertEqual(entries['scene.bin'][580:584],bytes([7])*4)

    def test_noop_and_check_never_change_source(self):
        before=source_files(self.root);self.save(self.open());self.assertEqual(source_files(self.root),before)
        self.save(self.change(self.open()),check=True);self.assertEqual(source_files(self.root),before)

    def test_used_wall_and_switch_aliases_cannot_be_removed(self):
        state=self.open();state['aliases']=[row for row in state['aliases'] if row[0]!='SSAWALL']
        with self.assertRaisesRegex(ValueError,'used by'):self.save(state)
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']={'switches':[{'line':0,'onTexture':'OLD'}]};tool.write_atomic(path,tool.dump(obj))
        state=self.open();state['aliases']=state['aliases'][:1]
        with self.assertRaisesRegex(ValueError,'OLD'):self.save(state)

    def test_invalid_aliases_duplicate_names_and_wrong_asset_types(self):
        for key,ref in [('TOO_LONG9','families:material/wall'),('../BAD','families:material/wall'),('CON','families:material/wall'),('ssawall','families:material/wall'),('NEW','families:palette/main'),('NEW','families:material/missing')]:
            state=self.open();state['aliases'].append([key,ref]);before=source_files(self.root)
            with self.subTest(key=key,ref=ref),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(source_files(self.root),before)
        state=self.open();state['materials'].append(state['materials'][0])
        with self.assertRaisesRegex(ValueError,'duplicate'):self.save(state)

    def test_single_palette_material_and_map_mismatch_rejection(self):
        colors=list(self.palette);colors[1]^=1;tool.write_atomic(self.root/'images/next.png',encode(64,64,bytes([7])*4096,colors))
        with self.assertRaises(ValueError):self.save(self.change(self.open()))
        tool.write_atomic(self.root/'images/next.png',encode(64,64,bytes([7])*4096,self.palette))
        tool.add(self.root,'palette','different');path=self.root/'definitions/palette/different.palette.json';obj=tool.read_json(path);obj['colors']=colors;tool.write_atomic(path,tool.dump(obj))
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['palette']='families:palette/different';tool.write_atomic(path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'family palette'):self.save(self.open())

    def test_inactive_family_does_not_touch_active_resources(self):
        tool.add(self.root,'family','other');self.path='definitions/family/other.family.json';before=source_files(self.root)
        state=self.open();state['materials']=[['new','families:material/next']];state['aliases']=[['SSAWALL','families:material/next']];self.save(state)
        after=source_files(self.root);self.assertEqual([name for name in before if before[name]!=after[name]],[self.path])

    def test_linked_local_bindings_keep_dependency_and_override_metadata(self):
        manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'campaign','release':'0.1.0'}]
        manifest['requiredCapabilities']=['indexed-world-v1'];manifest['overrides']={'campaign:material/wall':'families:material/next'}
        tool.write_atomic(self.root/'mod.json',tool.dump(manifest));before=(self.root/'mod.json').read_bytes()
        self.save(self.change(self.open()));self.assertEqual((self.root/'mod.json').read_bytes(),before)
        self.assertEqual(dict(self.open()['aliases'])['SSAWALL'],'families:material/next')

    def test_resource_collisions_independent_edits_and_filename_case(self):
        for path in ('resources/textures/NEW.png','resources/textures/OLD.png','resources/textures/SSAWALL.png','resources/textures/new.png'):
            original=source_files(self.root);tool.write_atomic(self.root/path,encode(64,64,bytes([13])*4096,self.palette));before=source_files(self.root)
            with self.subTest(path=path),self.assertRaises(ValueError):self.save(self.change(self.open()))
            self.assertEqual(source_files(self.root),before)
            if path in original:tool.write_atomic(self.root/path,original[path])
            else:(self.root/path).unlink()

    def test_stale_snapshot_and_failed_folder_transaction_preserve_everything(self):
        state=self.change(self.open());(self.root/'notes.txt').write_text('external change')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.change(self.open());before=source_files(self.root);original=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path).name=='NEW.png' and not failed:failed=True;raise OSError('injected texture publication failure')
            return original(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):self.save(state)
        self.assertEqual(source_files(self.root),before)

    def test_private_exchange_limits_and_malformed_inputs(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*(editor.MAX_STATE+1)):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for rows in ([['A','B']]*4097,[['A','B','C']],[['a\nb','x']],[['a'*1025,'x']]):
            bad=copy.deepcopy(state);bad['aliases']=rows
            with self.assertRaises(ValueError):editor.pack(bad)
        empty=dict(state,materials=[],aliases=[]);self.assertEqual(editor.unpack(editor.pack(empty)),empty)

    def test_material_profile_and_animation_validation(self):
        path=self.root/'definitions/material/next.material.json';original=tool.read_json(path)
        for field,value in [('opacity',{'mode':'blend','alpha':0.5}),('worldUnitsPerTexel',4),('wrapU','clamp'),('animation',{'frames':[{'image':'images/next.png','ticks':0}]*2,'loop':True})]:
            obj=copy.deepcopy(original);obj[field]=value;tool.write_atomic(path,tool.dump(obj))
            with self.subTest(field=field),self.assertRaises(ValueError):self.save(self.change(self.open()))
        tool.write_atomic(path,tool.dump(original));tool.write_atomic(self.root/'images/next.png',encode(256,256,bytes([7])*65536,self.palette))
        with self.assertRaisesRegex(ValueError,'map profile'):self.save(self.change(self.open()))


if __name__=='__main__':unittest.main()
