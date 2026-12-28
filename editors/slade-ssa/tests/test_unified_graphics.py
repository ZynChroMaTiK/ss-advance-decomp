import hashlib,json,shutil,struct,tempfile,unittest,zipfile,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import base_textures,base_graphics,source_mod
from png_profile import encode
from texture_fixtures import ROM,paint


@unittest.skipUnless(ROM.exists(),'local original ROM required')
class UnifiedGraphicsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.fixture=tempfile.TemporaryDirectory();cls.original=Path(cls.fixture.name)/'original'
        base_textures.create(cls.original,'walls',ROM,'egypt',tool)
    @classmethod
    def tearDownClass(cls):cls.fixture.cleanup()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.work=Path(self.temp.name);self.root=self.work/'source';shutil.copytree(self.original,self.root)
    def signature(self):
        return {p.relative_to(self.root).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in self.root.rglob('*') if p.is_file()}
    def test_legacy_and_converted_archive_have_identical_graphics(self):
        paint(self.root,1);before=self.signature();packed=self.work/'legacy.gro';tool.pack(self.root,packed)
        expected=base_graphics.compile_overrides(self.root,ROM,tool)
        converted=self.work/'unified.gro';base_graphics.convert(packed,converted,ROM,tool)
        restored=self.work/'restored';tool.unpack(converted,restored);m=tool.manifest(restored)
        self.assertFalse(m['overrides']);self.assertEqual(len(m['graphics']),303)
        self.assertIn('walls:palette/original-sprites',m['assets'])
        self.assertEqual(expected,base_graphics.compile_overrides(restored,ROM,tool))
        self.assertEqual(before,self.signature())
        cache=self.work/'cache'
        for path in (packed,converted):
            prepared=source_mod.prepare(path,ROM,cache);self.assertEqual(prepared['kind'],'graphics')
            with zipfile.ZipFile(prepared['path']) as archive:
                self.assertEqual(archive.read('content/graphics.bin'),expected['graphics.bin'])
                self.assertEqual(json.loads(archive.read('mod.json'))['requiredCapabilities'],['original-graphics-v1'])
    def test_explicit_mip_only_edit_is_preserved(self):
        m=tool.manifest(self.root);identity=next(iter(m['overrides'].values()));path=self.root/m['assets'][identity];obj=tool.read_json(path)
        colors,images=base_textures.catalog(ROM.read_bytes(),'egypt');obj['mips']=[]
        for mip in (1,2):
            im=images[0]['mips'][mip];pixels=bytearray(im['pixels'])
            if mip==1:pixels[0]^=1
            rel=f'images/explicit-{mip}.png';tool.write_atomic(self.root/rel,encode(im['width'],im['height'],pixels,colors));obj['mips'].append(rel)
        tool.write_atomic(path,tool.dump(obj));expected=base_graphics.compile_overrides(self.root,ROM,tool)
        self.assertEqual(struct.unpack_from('<I',expected['graphics.bin'],8)[0],1)
        output=self.work/'converted.gro';base_graphics.convert(self.root,output,ROM,tool);restored=self.work/'restored';tool.unpack(output,restored)
        self.assertEqual(expected,base_graphics.compile_overrides(restored,ROM,tool))
    def test_source_output_and_invalid_edit_protection(self):
        paint(self.root,1)
        with self.assertRaises(ValueError):base_graphics.convert(self.root,self.root/'mod.gro',ROM,tool)
        packed=self.work/'same.gro';tool.pack(self.root,packed)
        with self.assertRaises(ValueError):base_graphics.convert(packed,packed,ROM,tool)
        m=tool.manifest(self.root);obj=tool.read_json(self.root/m['assets'][next(iter(m['overrides'].values()))])
        (self.root/obj['image']).write_bytes(b'invalid');output=self.work/'output.gro';output.write_bytes(b'previous')
        with self.assertRaises(ValueError):base_graphics.convert(self.root,output,ROM,tool)
        self.assertEqual(output.read_bytes(),b'previous')
    def test_conversion_keeps_existing_palette_definitions(self):
        paint(self.root,1);tool.add(self.root,'palette','original-sprites');m=tool.manifest(self.root)
        existing=self.root/m['assets']['walls:palette/original-sprites'];saved=existing.read_bytes()
        output=self.work/'converted.gro';base_graphics.convert(self.root,output,ROM,tool)
        restored=self.work/'restored';tool.unpack(output,restored);converted=tool.manifest(restored)
        self.assertEqual((restored/converted['assets']['walls:palette/original-sprites']).read_bytes(),saved)
        self.assertIn('walls:palette/original-sprites-1',converted['assets'])
    def test_new_wall_import_uses_canonical_graphics_manifest(self):
        root=self.work/'new';base_graphics.create(root,'rome',ROM,tool,'rome');m=tool.manifest(root)
        self.assertFalse(m['overrides']);self.assertEqual(len(m['graphics']),363)
        self.assertTrue(all(key.startswith('wall/rome/') for key in m['graphics']))
        path=root/m['graphics']['wall/rome/000/0']
        from png_profile import decode
        colors,_=base_textures.catalog(ROM.read_bytes(),'rome');im=decode(path.read_bytes(),colors);pixels=bytearray(im['pixels']);pixels[0]^=1
        tool.write_atomic(path,encode(im['width'],im['height'],pixels,colors))
        result=source_mod.prepare(root,ROM,self.work/'cache');self.assertEqual((result['kind'],result['level']),('graphics',6))

if __name__=='__main__':unittest.main()
