import copy
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zipfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
import png_profile as png
import ssa_tool as tool
import map_source
from catalog import TEMPLATES, schema


class PNGTests(unittest.TestCase):
    def setUp(self):
        self.palette = [i | (i << 5) | (i << 10) for i in range(32)] * 8

    def test_all_indices_duplicate_colors_and_mask_policy(self):
        pixels = bytes(range(256)) * 3
        for masked in (False, True):
            encoded = png.encode(256, 3, pixels, self.palette, masked)
            decoded = png.decode(encoded, self.palette)
            self.assertEqual(decoded['pixels'], pixels)
            self.assertEqual(decoded['masked'], masked)
            self.assertEqual(decoded['palette'], png.palette_bytes(self.palette))
            self.assertEqual(b'tRNS' in encoded, masked)

    def test_all_filters(self):
        # Independently encode known rows with each PNG prediction algorithm.
        rows = [bytes((x * 17 + y * 29) % 256 for x in range(13)) for y in range(5)]
        filtered = bytearray()
        for y, row in enumerate(rows):
            filtered.append(y)
            prior = rows[y-1] if y else bytes(13)
            for x, value in enumerate(row):
                a, b, c = row[x-1] if x else 0, prior[x], prior[x-1] if x else 0
                if y == 4:
                    p = a+b-c
                    pred = min((a,b,c), key=lambda n: abs(n-p))
                else:
                    pred = (0, a, b, (a+b)//2)[y]
                filtered.append((value-pred) & 255)
        image = (png.SIGNATURE + png.chunk(b'IHDR', struct.pack('>IIBBBBB',13,5,8,3,0,0,0))
                 + png.chunk(b'PLTE',png.palette_bytes(self.palette))
                 + png.chunk(b'IDAT',zlib.compress(filtered)) + png.chunk(b'IEND',b''))
        self.assertEqual(png.decode(image)['pixels'],b''.join(rows))

    def test_rejected_profiles_and_corruption(self):
        header = png.SIGNATURE + png.chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,3,0,0,0))
        palette = png.chunk(b'PLTE',png.palette_bytes(self.palette))
        end = png.chunk(b'IDAT',zlib.compress(b'\0\1'))+png.chunk(b'IEND',b'')
        good = header+palette+end
        variants = [good[:-1],good+b'junk',good[:35]+b'bad'+good[38:],
                    header+palette+png.chunk(b'tRNS',b'\xff\0')+end,
                    header+palette+png.chunk(b'tRNS',b'\0\x80')+end,
                    header+palette+png.chunk(b'acTL',bytes(8))+end,
                    header+palette+png.chunk(b'IDAT',zlib.compress(b'\0\1extra'))+png.chunk(b'IEND',b''),
                    header+palette+png.chunk(b'IDAT',zlib.compress(b'\0\1')+zlib.compress(b''))+png.chunk(b'IEND',b''),
                    header+palette+png.chunk(b'IDAT',zlib.compress(b'\5\1'))+png.chunk(b'IEND',b''),
                    header+palette+palette+end,
                    header+png.chunk(b'PLTE',bytes(3))+end]
        for data in variants:
            with self.subTest(data=data[:45]), self.assertRaises(ValueError): png.decode(data)
        wrong = list(self.palette); wrong[1] = 1234
        with self.assertRaises(ValueError): png.decode(good,wrong)

    def test_profile_dimension_and_palette_limits(self):
        for width,height in ((0,1),(-1,1),(4097,1),(1,4097)):
            with self.assertRaises(ValueError): png.encode(width,height,b'',self.palette)
        with self.assertRaises(ValueError): png.encode(1,1,b'\0',self.palette[:-1])
        with self.assertRaises(ValueError): png.encode(1,1,b'\0',[True]*256)


class MapTests(unittest.TestCase):
    def test_zip_interchange_roundtrip(self):
        text=map_source.room()
        self.assertEqual(map_source.read_zip(map_source.make_zip(text)),text)
        obj=map_source.parse(text)
        self.assertEqual(len(obj['vertex']),4)
        self.assertEqual(len(obj['linedef']),4)
        self.assertFalse(obj['editor']['compiled'])

    def test_reject_unsupported_and_invalid_references(self):
        text=map_source.room()
        for invalid in (text.replace('"SSA"','"ZDoom"',1),
                        text.replace('v1 = 0','v1 = 999'),
                        text.replace('user_ssa_id = "vertex-1"','user_ssa_id = "vertex-0"'),
                        text.replace('x = 256','x = 256.5'),
                        text.replace('blocking = true','special = 80'), text[:-5]):
            with self.subTest(invalid=invalid[-30:]), self.assertRaises((ValueError,IndexError)):
                map_source.parse(invalid)


class ProjectTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.root=Path(self.temp.name)/'project'
        tool.init(self.root,'temple')

    def tearDown(self): self.temp.cleanup()

    def test_new_project_and_resources(self):
        report=tool.validate(self.root)
        self.assertEqual(report['errors'],[])
        self.assertFalse(report['runtimeReady'])
        self.assertEqual(len((self.root/'resources/PLAYPAL').read_bytes()),768)
        self.assertEqual(len(list((self.root/'resources/flats').glob('*.png'))),256)
        self.assertFalse(list(self.root.rglob('*.zip')))
        tool.new_map(self.root,'first')
        self.assertEqual(tool.validate(self.root)['errors'],[])

    def test_every_asset_template_registers_and_has_schema(self):
        for kind in TEMPLATES:
            rel=tool.add(self.root,kind,'test')
            obj=tool.read_json(self.root/rel)
            self.assertEqual(obj['id'],'temple:'+kind+'/test')
            s=schema(kind)
            self.assertTrue(set(s['required']) <= set(obj))
            self.assertTrue(set(obj) <= set(s['properties']))
            optional={'map':{'musicEvents','soundEvents','ambientEmitters'}}
            self.assertEqual(set(s['properties'])-set(obj), optional.get(kind,set()))
        self.assertEqual(len(tool.manifest(self.root)['assets']),len(TEMPLATES)+3)
        # Unassigned assets must be reported, not certified runtime-ready.
        self.assertTrue(tool.validate(self.root)['errors'])

    def test_registry_and_paths(self):
        for path in ('../escape','C:/escape','/escape','a\\b','a//b','con.txt','x.','a/../b'):
            with self.assertRaises(ValueError): tool.safe_path(self.root,path)
        m=tool.manifest(self.root)
        m['assets']['temple:material/wall']='definitions/material/Wall.material.json'
        tool.save_manifest(self.root,m)
        self.assertTrue(tool.validate(self.root)['errors'])

    def test_duplicate_keys_and_wrong_types(self):
        p=self.root/'duplicate.json'; p.write_text('{"a":1,"a":2}')
        with self.assertRaises(ValueError): tool.read_json(p)
        p.write_text('{"nested":{"bad":1e999}}')
        with self.assertRaises(ValueError): tool.read_json(p)
        p=self.root/'definitions/material/wall.material.json'
        obj=tool.read_json(p); obj['image']=123
        p.write_bytes(tool.dump(obj))
        self.assertTrue(tool.validate(self.root)['errors'])

    def test_explicit_palette_migration_preserves_indices(self):
        image_path=self.root/'images/wall.png'
        upper_path=self.root/'images/UPPER.PNG'
        upper_path.write_bytes(image_path.read_bytes())
        before=png.decode(image_path.read_bytes())
        colors=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        colors[1]=31
        (self.root/'palettes/main.pal').write_bytes(png.palette_bytes(colors))
        tool.apply_palette(self.root)
        after=png.decode(image_path.read_bytes(),colors)
        self.assertEqual(before['pixels'],after['pixels'])
        self.assertEqual(png.decode(upper_path.read_bytes(),colors)['pixels'],before['pixels'])
        self.assertTrue((self.root.parent/(self.root.name+'.palette-backup.gro')).exists())
        self.assertEqual(tool.validate(self.root)['errors'],[])

    def test_map_family_and_placement_assignments(self):
        tool.new_map(self.root,'first')
        path=self.root/'maps/first.udmf'
        text=map_source.read_source(path.read_bytes())
        path.write_bytes(map_source.encode_source(text.replace('SSAWALL','OUTSIDE')))
        self.assertTrue(any('selected family' in e for e in tool.validate(self.root)['errors']))
        path.write_bytes(map_source.encode_source(text.replace('type = 1;', 'type = 100;')))
        self.assertTrue(any('placement definition' in e for e in tool.validate(self.root)['errors']))
        path.write_bytes(map_source.encode_source(text.replace('namespace = "SSA"', 'namespace = "ssa"')))
        self.assertEqual(tool.validate(self.root)['errors'],[])

    def test_mask_mismatch_and_palette_drift(self):
        path=self.root/'definitions/material/wall.material.json'
        obj=tool.read_json(path); obj['opacity']['mode']='masked'
        path.write_bytes(tool.dump(obj))
        self.assertTrue(any('opacity' in e for e in tool.validate(self.root)['errors']))
        obj['opacity']['mode']='opaque'; path.write_bytes(tool.dump(obj))
        palette=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        palette[1]=999
        (self.root/'images/wall.png').write_bytes(png.encode(64,64,bytes([1])*4096,palette))
        self.assertTrue(any('palette' in e for e in tool.validate(self.root)['errors']))

    def test_no_overwrite_and_no_runtime_pack(self):
        before=(self.root/'images/wall.png').read_bytes()
        with self.assertRaises(ValueError): tool.new_image(self.root,'wall',2,2,True)
        with self.assertRaises(ValueError): tool.init(self.root,'other')
        with self.assertRaises(ValueError): tool.pack(self.root,Path(self.temp.name)/'mod.ssamod')
        self.assertEqual((self.root/'images/wall.png').read_bytes(),before)

    def test_reproducible_authoring_archive(self):
        a,b=Path(self.temp.name)/'a.ssaproj',Path(self.temp.name)/'b.ssaproj'
        tool.pack(self.root,a); tool.pack(self.root,b)
        self.assertEqual(a.read_bytes(),b.read_bytes())
        with zipfile.ZipFile(a) as archive:
            index=json.loads(archive.read('authoring-index.json'))
            self.assertNotIn('authoring-index.json',index['files'])
            self.assertFalse(index['runtimeReady'])
            for path,digest in index['files'].items():
                self.assertEqual(tool.hashlib.sha256(archive.read(path)).hexdigest(),digest)

    def test_wav_and_xm_headers(self):
        path=self.root/'sound.wav'
        fmt=struct.pack('<HHIIHH',1,1,22050,44100,2,16)
        wave=b'WAVE'+b'fmt '+struct.pack('<I',16)+fmt+b'data'+struct.pack('<I',2)+b'\0\0'
        path.write_bytes(b'RIFF'+struct.pack('<I',len(wave))+wave)
        tool.validate_audio(path,'sound')
        path.write_bytes(path.read_bytes()[:-1])
        with self.assertRaises(ValueError): tool.validate_audio(path,'sound')
        path.write_bytes(bytes(336))
        with self.assertRaises(ValueError): tool.validate_audio(path,'music')


if __name__=='__main__': unittest.main()
