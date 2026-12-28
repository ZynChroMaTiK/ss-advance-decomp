import copy
import shutil
import struct
import sys
import tempfile
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import base_textures as base
import png_profile as png
import ssa_tool as tool
from texture_fixtures import ROM,paint

@unittest.skipUnless(ROM.exists(),'local original ROM required')
class BaseTextureTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.scratch=tempfile.TemporaryDirectory();cls.source=Path(cls.scratch.name)/'source'
        base.create(cls.source,'textures',ROM,'egypt',tool)
    @classmethod
    def tearDownClass(cls):cls.scratch.cleanup()
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)/'project';shutil.copytree(self.source,self.root)
    def compile(self):return base.compile_overrides(self.root,ROM,tool)
    def test_catalog_both_families_and_mips(self):
        data=base.read_rom(ROM)
        for family,count in zip(base.FAMILIES,base.COUNTS):
            colors,images=base.catalog(data,family)
            self.assertEqual(len(images),count);self.assertEqual(len(colors),256)
            self.assertEqual(len({r['id'] for r in images}),count)
            for record in images:
                for mip,im in enumerate(record['mips']):
                    self.assertEqual(len(im['pixels']),im['width']*im['height'])
                    self.assertEqual(im['width'],record['mips'][0]['width']>>mip)
            self.assertEqual(len(base.describe(ROM,family)['textures']),count)
    def test_noop_and_changed_only_deterministic_mips(self):
        with self.assertRaisesRegex(ValueError,'no changed'):self.compile()
        paint(self.root,1);entries=self.compile();self.assertEqual(entries,self.compile())
        binary=entries['overrides.bin'];self.assertEqual(struct.unpack_from('<HHI',binary,8),(0,1,0))
        index,name,w,h,n=struct.unpack_from('<H8sHHI',binary,560)
        self.assertEqual(index,0);self.assertEqual(len(binary),578+n)
        source=png.decode((self.root/'images/tex000.png').read_bytes())['pixels']
        at=578
        for mip in range(3):
            expected=bytes(source[(y<<mip)*w+(x<<mip)] for x in range(w>>mip) for y in range(h>>mip))
            self.assertEqual(binary[at:at+len(expected)],expected);at+=len(expected)
    def test_source_zip_roundtrip(self):
        paint(self.root,1);archive=Path(self.temp.name)/'textures.ssaproj';tool.pack(self.root,archive)
        restored=Path(self.temp.name)/'restored';tool.unpack(archive,restored)
        self.assertEqual(self.compile(),base.compile_overrides(restored,ROM,tool))
    def test_wrong_palette_rejected_even_with_matching_pngs(self):
        obj=tool.read_json(self.root/'definitions/palette/main.palette.json');obj['colors'][0]^=1
        (self.root/'palettes/main.pal').write_bytes(png.palette_bytes(obj['colors']));tool.apply_palette(self.root)
        with self.assertRaisesRegex(ValueError,'exactly match'):self.compile()
    def test_dimensions_mask_and_material_policy(self):
        path=self.root/'images/tex000.png';old=path.read_bytes();im=png.decode(old)
        colors=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        for masked,w,h in ((False,16,16),(True,im['width'],im['height'])):
            path.write_bytes(png.encode(w,h,bytes(w*h),colors,masked))
            with self.assertRaises(ValueError):self.compile()
        path.write_bytes(old)
        path=self.root/'definitions/material/tex000.material.json';obj=tool.read_json(path);obj['wrapU']='clamp';path.write_bytes(tool.dump(obj))
        with self.assertRaises(ValueError):self.compile()
    def test_authored_mips_and_bad_mip_dimensions(self):
        colors,images=base.catalog(base.read_rom(ROM),'egypt');im=images[0]['mips'][0]
        path=self.root/'definitions/material/tex000.material.json';obj=tool.read_json(path)
        obj['mips']=['images/half.png','images/quarter.png'];path.write_bytes(tool.dump(obj))
        for mip,name in enumerate(obj['mips'],1):
            w,h=im['width']>>mip,im['height']>>mip
            (self.root/name).write_bytes(png.encode(w,h,bytes([93])*w*h,colors))
        binary=self.compile()['overrides.bin'];self.assertEqual(struct.unpack_from('<H',binary,10)[0],1)
        (self.root/obj['mips'][1]).write_bytes(png.encode(1,1,b'\x5d',colors))
        with self.assertRaisesRegex(ValueError,'mip'):self.compile()
    def test_ids_mixing_and_foreign_replacements(self):
        original=tool.manifest(self.root)
        for key,value in [('base:material/rome/000','textures:material/tex000'),('base:material/egypt/101','textures:material/tex000'),
                          ('base:sprite/000','textures:material/tex000'),('base:material/egypt/000','other:material/wall')]:
            m=copy.deepcopy(original);m['overrides'][key]=value
            with self.assertRaises(ValueError):base.check_overrides(m)
    def test_rom_and_output_guards(self):
        wrong=Path(self.temp.name)/'wrong.gba';data=bytearray(ROM.read_bytes());data[0]^=1;wrong.write_bytes(data)
        with self.assertRaisesRegex(ValueError,'modified'):base.read_rom(wrong)
        with self.assertRaises(ValueError):base.export(self.root,ROM,self.root/'bad.zip',tool)
        with self.assertRaises(ValueError):base.create(self.root,'textures',ROM,'egypt',tool)
    def test_unsupported_assets_and_wrong_compiler_rejected(self):
        import room_compiler
        import map_compiler
        for compiler in (room_compiler.compile_room,map_compiler.compile_map):
            with self.assertRaisesRegex(ValueError,'Original Texture Overrides'):compiler(self.root,'missing:map/id',tool)
        tool.add(self.root,'locale','extra')
        with self.assertRaisesRegex(ValueError,'only palettes'):self.compile()
