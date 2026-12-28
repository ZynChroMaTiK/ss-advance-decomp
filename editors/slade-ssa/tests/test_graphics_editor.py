import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import graphics_editor as editor,ssa_tool as tool,base_graphics,base_textures
from png_profile import encode,decode
from sprite_editor import source_files
from texture_fixtures import ROM


def fixture(root,catalog=None):
    tool.init(root,'bindings');tool.new_map(root,'first')
    assets=catalog or base_graphics.catalog(base_textures.read_rom(ROM))
    base_graphics.declare_palettes(root,base_textures.read_rom(ROM),tool)
    m=tool.manifest(root);m['graphics']={}
    keys=['wall/egypt/000/0','wall/rome/000/0','sky/egypt','sky/rome','sprite/000','menu/00','netricsa/00','story/00','menu/06','decal/water/glints',next(k for k in assets if k.startswith('actor/'))]
    for key in keys:
        im=assets[key];pixels=bytearray(im['pixels'])
        if key!='wall/egypt/000/0':pixels[0]=1 if pixels[0]!=1 else 2
        path='original/'+key+'.png';tool.write_atomic(root/path,encode(im['width'],im['height'],pixels,im['palette'],im.get('masked',False)));m['graphics'][key]=path
    im=assets['wall/egypt/000/0'];pixels=bytearray(im['pixels']);pixels[0]^=1
    tool.write_atomic(root/'images/edited-wall.png',encode(im['width'],im['height'],pixels,im['palette']))
    tool.save_manifest(root,m);return assets


@unittest.skipUnless(ROM.exists(),'local original ROM required')
class GraphicsEditorTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):cls.catalog=base_graphics.catalog(base_textures.read_rom(ROM))
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';fixture(self.root,self.catalog)
        self.request=self.work/'request.bin';self.model=self.work/'model.zip'
        cache=patch.object(base_graphics,'catalog',return_value=self.catalog);cache.start();self.addCleanup(cache.stop)
    def open(self,source=None):
        editor.inspect(source or self.root,ROM,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def changed(self,source=None):
        state=self.open(source)
        for row in state['tables']['bindings']:
            if row[0]=='wall/egypt/000/0':row[1]='images/edited-wall.png'
        return state
    def save(self,state,source=None,check=False,output=None,selected=0):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,ROM,tool,check,output,selected)
    def image(self,key,pixels=None,palette=None,masked=None,width=None,height=None,path='images/probe.png'):
        im=self.catalog[key];tool.write_atomic(self.root/path,encode(width or im['width'],height or im['height'],im['pixels'] if pixels is None else pixels,palette or im['palette'],im.get('masked',False) if masked is None else masked));return path
    def test_folder_gro_roundtrip_preserves_everything_except_mapping(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,True);self.assertEqual(before,source_files(source));self.save(state,source)
            after=source_files(source);self.assertEqual(set(before),set(after));self.assertEqual({k for k in before if before[k]!=after[k]},{'mod.json'})
            old=tool.parse_json(before['mod.json'].decode());new=tool.parse_json(after['mod.json'].decode());self.assertEqual({k for k in old if old[k]!=new[k]},{'graphics'})
            self.assertEqual(self.open(source)['tables'],state['tables'])
    def test_preview_matches_compiler_and_is_readonly(self):
        state=self.changed();before=source_files(self.root);row=next(i for i,r in enumerate(state['tables']['bindings']) if r[0]=='wall/egypt/000/0');out=self.work/'preview.zip'
        info=self.save(state,output=out,selected=row);self.assertIn('11 effective changed targets',info);self.assertEqual(before,source_files(self.root))
        with zipfile.ZipFile(out) as archive:
            old=decode(archive.read('original.png'));new=decode(archive.read('replacement.png'))
        self.assertEqual(old['pixels'],self.catalog['wall/egypt/000/0']['pixels']);self.assertEqual(new['pixels'],decode(before['images/edited-wall.png'])['pixels'])
        self.save(state);compiled=base_graphics.compile_overrides(self.root,ROM,tool)['graphics.bin'];self.assertEqual(compiled[64],new['pixels'][0])
    def test_noop_empty_removal_and_original_reference(self):
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))
        state=self.open();state['tables']['bindings']=[['wall/egypt/000/0','original/wall/egypt/000/0.png']];self.assertIn('0 effective changed targets',self.save(state))
        with self.assertRaisesRegex(ValueError,'no changed'):base_graphics.compile_overrides(self.root,ROM,tool)
        state=self.open();state['tables']['bindings']=[];self.save(state);self.assertNotIn('graphics',tool.manifest(self.root));self.assertEqual(self.open()['tables']['bindings'],[])
        self.assertTrue((self.root/'images/edited-wall.png').exists())
    def test_missing_duplicate_unknown_case_and_reserved_paths(self):
        for rows in ([['unknown','images/edited-wall.png']],[['wall/egypt/000/0','missing.png']],[['wall/egypt/000/0','images/Edited-wall.png']],
                     [['wall/egypt/000/0','../outside.png']],[['wall/egypt/000/0','resources/textures/SSAWALL.png']],
                     [['wall/egypt/000/0','images/edited-wall.png']]*2):
            state=self.open();state['tables']['bindings']=rows;before=source_files(self.root)
            with self.subTest(rows=rows),self.assertRaises((ValueError,FileNotFoundError)):self.save(state)
            self.assertEqual(before,source_files(self.root))
    def test_dimensions_palette_mask_and_font_limits(self):
        im=self.catalog['wall/egypt/000/0']
        cases=[self.image('wall/egypt/000/0',b'\1',width=1,height=1),self.image('wall/egypt/000/0',palette=list(reversed(im['palette'])),path='images/palette.png'),
               self.image('wall/egypt/000/0',masked=True,path='images/mask.png')]
        font=self.catalog['menu/06'];pixels=bytearray(font['pixels']);pixels[-1]=1
        cases.append(self.image('menu/06',pixels,path='images/font.png'))
        for i,path in enumerate(cases):
            state=self.open();state['tables']['bindings']=[['menu/06' if i==3 else 'wall/egypt/000/0',path]]
            with self.subTest(path=path),self.assertRaises(ValueError):self.save(state)
    def test_sprite_parts_and_semantic_inks(self):
        for key,im in self.catalog.items():
            if im['layout']!='sprite':continue
            covered={(y-im['top']+yy)*im['width']+x-im['left']+xx for x,y,w,h,t in im['parts'] for yy in range(h) for xx in range(w)}
            holes=set(range(im['width']*im['height']))-covered
            if holes:break
        self.assertTrue(holes);pixels=bytearray(im['pixels']);pixels[next(iter(holes))]=1;path=self.image(key,pixels)
        state=self.open();state['tables']['bindings']=[[key,path]]
        with self.assertRaisesRegex(ValueError,'outside original pieces'):self.save(state)
        key='decal/water/glints';pixels=bytearray(self.catalog[key]['pixels']);pixels[0]=4;path=self.image(key,pixels)
        state=self.open();state['tables']['bindings']=[[key,path]]
        with self.assertRaisesRegex(ValueError,'semantic ink'):self.save(state)
    def test_legacy_decal_priority_and_normalization(self):
        key='decal/stains-0';im=self.catalog[key];pixels=bytearray(im['pixels']);pixels[128]^=1
        changed=self.image(key,pixels,path='images/stain.png');original=self.image(key,path='images/stain-original.png')
        state=self.open();state['tables']['bindings']=[['decal/floor/stains-0',changed],[key,original]]
        before=source_files(self.root);out=self.work/'preview.zip';info=self.save(state,output=out,selected=0);self.assertIn('shadowed',info);self.assertIn('0 effective changed targets',info);self.assertEqual(before,source_files(self.root))
        key='decal/floor/edges';im=self.catalog[key];path=self.image(key,im['pixels'][:256*128],width=256,height=128)
        state=self.open();state['tables']['bindings']=[[key,path]];self.save(state,output=out)
        with zipfile.ZipFile(out) as archive:self.assertEqual(decode(archive.read('replacement.png'))['height'],256)
    def test_stale_recheck_and_atomic_failure(self):
        state=self.changed();tool.write_atomic(self.root/'notes.txt',b'new')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();plan=editor.plan
        def mutate(*args,**kw):
            result=plan(*args,**kw);tool.write_atomic(self.root/'notes.txt',b'changed during');return result
        with patch.object(editor,'plan',side_effect=mutate),self.assertRaisesRegex(ValueError,'changed during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))
    def test_legacy_overrides_and_unresolved_dependencies_rejected(self):
        original=tool.manifest(self.root)
        for field,value in [('overrides',{'base:material/egypt/000':'bindings:material/wall'}),('dependencies',['other'])]:
            m=copy.deepcopy(original)
            if field=='overrides':m.pop('graphics')
            m[field]=value;tool.save_manifest(self.root,m);before=source_files(self.root)
            with self.subTest(field=field),self.assertRaises(ValueError):self.open()
            self.assertEqual(before,source_files(self.root))
        tool.save_manifest(self.root,original)

    def test_rom_target_output_and_ipc_bounds(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*(editor.MAX_STATE+1)):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for change in ('rows','string','target'):
            state=self.open()
            if change=='rows':state['tables']['bindings']=[['a','b']]*4097
            elif change=='string':state['tables']['bindings'][0][1]='x'*1025
            else:state['path']='other.json'
            with self.assertRaises(ValueError):self.save(state)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,ROM,self.root/'snapshot.zip',tool)
        with self.assertRaisesRegex(ValueError,'outside'):self.save(self.open(),output=self.root/'preview.zip')
        before_rom=ROM.read_bytes()
        with self.assertRaisesRegex(ValueError,'original ROM'):editor.inspect(self.root,ROM,ROM,tool)
        with self.assertRaisesRegex(ValueError,'original ROM'):self.save(self.open(),output=ROM)
        self.assertEqual(ROM.read_bytes(),before_rom)
        badrom=self.work/'bad.gba';badrom.write_bytes(b'wrong')
        with self.assertRaises(ValueError):editor.inspect(self.root,badrom,self.model,tool)
        data=bytearray(ROM.read_bytes());data[-1]^=1;badrom.write_bytes(data)
        with self.assertRaisesRegex(ValueError,'modified'):editor.inspect(self.root,badrom,self.model,tool)
        state=self.open()
        with self.assertRaisesRegex(ValueError,'select a binding'):self.save(state,output=self.work/'preview.zip',selected=-1)


if __name__=='__main__':unittest.main()
