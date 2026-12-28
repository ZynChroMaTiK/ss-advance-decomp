import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import entry_editor as editor,ssa_tool as tool,campaign_compiler
from sprite_editor import source_files
from png_profile import encode,decode
from campaign_fixtures import campaign


def fixture(root):
    identity=campaign(root,carry=False);tool.add(root,'sky','panorama');binding_fixture(root)
    palette=tool.read_json(root/tool.manifest(root)['assets'][tool.manifest(root)['editor']['palette']])['colors']
    for index,name in enumerate(('sky','sky-next')):
        tool.write_atomic(root/f'images/{name}.png',encode(640,120,bytes((x//16+y//8+index*7)%256 for y in range(120) for x in range(640)),palette))
    path=root/'definitions/sky/panorama.sky.json';obj=tool.read_json(path);obj['image']='images/sky.png';tool.write_atomic(path,tool.dump(obj))
    return identity


def binding_fixture(root):
    tool.add(root,'family','next');tool.add(root,'material','next')
    palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
    path=root/'definitions/material/next.material.json';obj=tool.read_json(path);obj['image']='images/wall-next.png'
    tool.write_atomic(path,tool.dump(obj));tool.write_atomic(root/obj['image'],encode(64,64,bytes([17])*4096,palette))
    path=root/'definitions/family/next.family.json';obj=tool.read_json(path);obj.update(materials={'wall':'campaign:material/next'},aliases={'SSAWALL':'campaign:material/next'})
    tool.write_atomic(path,tool.dump(obj))


class EntryEditorTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';self.identity=fixture(self.root)
        self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,kind='map',source=None):
        path='definitions/map/first.map.json' if kind=='map' else 'definitions/sky/panorama.sky.json'
        editor.inspect(source or self.root,path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False,output=None):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check,output)
    def field(self,state,key,value):
        for row in state['tables']['fields']:
            if row[0]==key:row[1]=value;return
        self.fail(key)
    def configured(self,source=None):
        state=self.open(source=source)
        for key,value in dict(titleOverride='true',title='Edited arrival',sky='campaign:sky/panorama',loadout='true',selected='3',health='150',armor='50').items():self.field(state,key,value)
        state['tables']['weapons'][2][1:]=['true','40'];return state

    def test_folder_gro_controls_preview_and_native_compilation(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.open('sky',source);self.field(state,'image','images/sky-next.png');self.save(state,source)
            state=self.configured(source);original=source_files(source);self.save(state,source,check=True);preview=self.work/'preview.zip';self.save(state,source,output=preview)
            self.assertEqual(original,source_files(source))
            with zipfile.ZipFile(preview) as archive:self.assertEqual(decode(archive.read('preview.png'))['pixels'],decode(before['images/sky-next.png'])['pixels'])
            self.save(state,source);after=source_files(source);self.assertEqual({n for n in before if before[n]!=after[n]},{state['path'],'definitions/sky/panorama.sky.json'})
            self.assertEqual(set(before),set(after));self.assertEqual(self.open(source=source)['tables'],state['tables'])
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            else:stage=source
            entries=campaign_compiler.compile_campaign(stage,self.identity,tool);self.assertIn('maps/000.zip',entries)

    def test_noop_preserves_sparse_loadout_and_blank_sky(self):
        for load in (None,{},dict(weapons=[3],selected=3,ammo={'3':1})):
            path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']={} if load is None else {'loadout':load};tool.write_atomic(path,tool.dump(obj))
            before=source_files(self.root);state=self.open();self.save(state);self.assertEqual(before,source_files(self.root))
            with self.assertRaisesRegex(ValueError,'fallback'):self.save(state,output=self.work/'preview.zip')

    def test_multiline_existing_title_and_linked_metadata_preserved(self):
        manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'basepack','release':'0.1.0'}]
        manifest['requiredCapabilities']=['indexed-world-v1'];manifest['overrides']={'basepack:material/wall':'campaign:material/wall'}
        tool.write_atomic(self.root/'mod.json',tool.dump(manifest));original=(self.root/'mod.json').read_bytes()
        state=self.configured();self.field(state,'title','Arrival\nNorth gate');self.save(state)
        state=self.open();before=source_files(self.root);self.save(state);self.assertEqual(before,source_files(self.root))
        self.assertEqual((self.root/'mod.json').read_bytes(),original)

    def test_wrong_image_path_and_reference_types(self):
        for image in ('../outside.png','images/missing.png','mod.json'):
            state=self.open('sky');self.field(state,'image',image)
            with self.subTest(image=image),self.assertRaises((ValueError,FileNotFoundError)):self.save(state)
        state=self.configured();self.field(state,'sky','campaign:map/second')
        with self.assertRaises(ValueError):self.save(state)

    def test_disable_overrides_retains_other_gameplay_and_sources(self):
        state=self.configured();self.save(state);path=self.root/state['path'];obj=tool.read_json(path);obj['gameplay']['events']=[dict(id='existing')];tool.write_atomic(path,tool.dump(obj))
        state=self.open();self.field(state,'titleOverride','false');self.field(state,'loadout','false');self.field(state,'sky','');self.save(state)
        obj=tool.read_json(path);self.assertEqual(obj['gameplay'],{'events':[dict(id='existing')]});self.assertEqual(obj['sky'],'')

    def test_runtime_weapon_and_ammunition_limits(self):
        for slot,cap in enumerate((100,300,300,25,10,3,10,10),3):
            state=self.configured();self.field(state,'selected',str(slot));state['tables']['weapons'][slot-1][1:]=['true',str(cap)];self.save(state,check=True)
            for amount in ('0',str(cap+1),'-1','1.0'):
                state['tables']['weapons'][slot-1][2]=amount
                with self.subTest(slot=slot,amount=amount),self.assertRaises(ValueError):self.save(state,check=True)
        state=self.configured();state['tables']['weapons'][2][1]='false'
        with self.assertRaisesRegex(ValueError,'owned and usable'):self.save(state)

    def test_scalar_title_and_fixed_weapon_rejections(self):
        for key,values in [('health',['0','201','nan']),('armor',['-1','101']),('selected',['0','11']),('title',['x'*64,'café']),('titleOverride',['yes']),('sky',['campaign:family/default','missing:sky/no'])]:
            for value in values:
                state=self.configured();self.field(state,key,value);before=source_files(self.root)
                with self.subTest(key=key,value=value),self.assertRaises(ValueError):self.save(state)
                self.assertEqual(before,source_files(self.root))
        for index,col,value in [(0,1,'false'),(0,2,'1'),(1,2,'1'),(2,0,'4'),(2,1,'yes')]:
            state=self.configured();state['tables']['weapons'][index][col]=value
            with self.assertRaises(ValueError):self.save(state)

    def test_sky_dimensions_transparency_palette_and_shared_consumers(self):
        state=self.configured();self.save(state);palette=tool.read_json(self.root/tool.manifest(self.root)['assets'][tool.manifest(self.root)['editor']['palette']])['colors']
        for width,height,masked in [(128,128,False),(640,120,True)]:
            (self.root/'images/bad.png').write_bytes(encode(width,height,bytes(width*height),palette,masked));state=self.open('sky');self.field(state,'image','images/bad.png')
            with self.assertRaises(ValueError):self.save(state)
        tool.add(self.root,'palette','other');path=self.root/'definitions/palette/other.palette.json';obj=tool.read_json(path);obj['colors'][0]^=1;tool.write_atomic(path,tool.dump(obj))
        path=self.root/'definitions/map/second.map.json';obj=tool.read_json(path);obj.update(sky='campaign:sky/panorama',palette='campaign:palette/other');tool.write_atomic(path,tool.dump(obj))
        state=self.open('sky');self.field(state,'image','images/sky-next.png')
        with self.assertRaisesRegex(ValueError,'palette'):self.save(state)

    def test_draft_sky_repair_and_unsupported_features(self):
        path=self.root/'definitions/sky/panorama.sky.json';original=tool.read_json(path);obj=dict(original,image='');tool.write_atomic(path,tool.dump(obj));state=self.open('sky');self.field(state,'image','images/sky.png');self.save(state)
        for key,value in [('angularCoverage',180),('verticalOffset',1),('scrollTicks',1)]:
            tool.write_atomic(path,tool.dump(dict(original,**{key:value})))
            with self.assertRaisesRegex(ValueError,'stationary'):self.open('sky')
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['netricsa']='campaign:netricsa/draft';tool.write_atomic(path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'unsupported'):self.open()

    def test_stale_recheck_and_failed_publication_preserve_source(self):
        state=self.configured();(self.root/'notes.txt').write_text('external edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.configured();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.configured(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected failure')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))

    def test_ipc_bounds_identity_and_output_protection(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for mutate in (lambda s:s['tables']['fields'].append(['extra','']),lambda s:s['tables']['weapons'].append(['11','true','0']),lambda s:s['tables']['fields'][1].__setitem__(1,'x'*1025)):
            bad=copy.deepcopy(state);mutate(bad)
            with self.assertRaises(ValueError):editor.pack(bad)
        state['tables']['fields'][0][0]='geometry'
        with self.assertRaisesRegex(ValueError,'renamed'):self.save(state)
        state=self.configured()
        with self.assertRaisesRegex(ValueError,'outside'):self.save(state,output=self.root/'preview.zip')


if __name__=='__main__':unittest.main()
