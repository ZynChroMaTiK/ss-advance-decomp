"""Regression tests for the implementation audit and SSA-only ZIP workflow."""
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch
import wave
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
import ssa_tool as tool
import map_source
import png_profile as png


class AuditRegressions(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name) / 'project'
        tool.init(self.root, 'audit')
        tool.new_map(self.root, 'first')

    def tearDown(self):
        self.temp.cleanup()

    def edit(self, rel, **fields):
        path = self.root / rel
        obj = tool.read_json(path)
        obj.update(fields)
        path.write_bytes(tool.dump(obj))

    def invalid(self):
        report = tool.validate(self.root)
        self.assertEqual(report['result'], 'fail', report)
        self.assertTrue(report['errors'])

    def snapshot(self):
        return {p.relative_to(self.root).as_posix():p.read_bytes() for p in self.root.rglob('*') if p.is_file()}

    def palette_edit(self):
        colors = tool.read_json(self.root / 'definitions/palette/main.palette.json')['colors']
        colors[1] = 31
        (self.root / 'palettes/main.pal').write_bytes(png.palette_bytes(colors))

    def test_export_preserves_nonasset_backup_and_rejects_reserved_index(self):
        (self.root / 'notes.bak').write_bytes(b'keep me')
        out = self.root.parent / 'export.ssaproj'
        tool.pack(self.root, out)
        with zipfile.ZipFile(out) as archive:
            self.assertEqual(archive.read('notes.bak'), b'keep me')
            for path, digest in json.loads(archive.read('authoring-index.json'))['files'].items():
                self.assertEqual(tool.hashlib.sha256(archive.read(path)).hexdigest(), digest)
        before = out.read_bytes()
        (self.root / 'authoring-index.json').write_bytes(b'{}')
        self.invalid()
        with self.assertRaises(ValueError):
            tool.pack(self.root, out)
        self.assertEqual(out.read_bytes(), before)

    def test_wrong_payload_extension_rejected(self):
        (self.root / 'wall.bak').write_bytes((self.root / 'images/wall.png').read_bytes())
        self.edit('definitions/material/wall.material.json', image='wall.bak')
        self.invalid()

    def test_project_zip_roundtrip_and_hash_failure_are_atomic(self):
        source = self.root.parent / 'project.ssaproj'
        target = self.root.parent / 'restored'
        tool.pack(self.root, source)
        tool.unpack(source, target)
        restored = {p.relative_to(target).as_posix():p.read_bytes() for p in target.rglob('*') if p.is_file()}
        self.assertEqual(restored, self.snapshot())
        with zipfile.ZipFile(source) as archive:
            entries = {name:archive.read(name) for name in archive.namelist()}
        entries['images/wall.png'] = b'corrupted'
        tool.write_zip(source, entries)
        rejected = self.root.parent / 'rejected'
        with self.assertRaisesRegex(ValueError, 'hash mismatch'):
            tool.unpack(source, rejected)
        self.assertFalse(rejected.exists())

    def test_project_zip_rejects_traversal_before_writing(self):
        source = self.root.parent / 'bad.ssaproj'
        tool.write_zip(source, {'../escape':b'x'})
        with self.assertRaises(ValueError):
            tool.unpack(source, self.root.parent / 'rejected')
        self.assertFalse((self.root.parent / 'escape').exists())
        tool.write_zip(source, {'authoring-index.json':b'[]'})
        with self.assertRaisesRegex(ValueError, 'index shape'):
            tool.unpack(source, self.root.parent / 'rejected')

    def test_family_aliases_are_isolated_and_palette_updates_every_resource(self):
        rel = tool.add(self.root, 'family', 'second')
        self.edit(rel, materials={'wall':'audit:material/wall'}, aliases={'SSAWALL':'audit:material/wall'})
        self.assertEqual(tool.validate(self.root)['errors'], [])
        tool.refresh_resources(self.root)
        tool.refresh_resources(self.root, 'audit:family/second')
        self.assertEqual(tool.manifest(self.root)['editor']['family'], 'audit:family/second')
        self.palette_edit()
        tool.apply_palette(self.root)
        expected = (self.root / 'palettes/main.pal').read_bytes()
        self.assertEqual((self.root/'resources/PLAYPAL').read_bytes(),expected)
        self.assertFalse(list(self.root.rglob('*.zip')))
        self.assertEqual(tool.validate(self.root)['errors'], [])
        tool.unpack(self.root.parent / 'project.palette-backup.gro', self.root.parent / 'palette-restored')

    def test_palette_preflight_failure_changes_nothing(self):
        self.edit('definitions/family/main.family.json', aliases={'SSAWALL':'audit:missing'})
        self.palette_edit()
        before = self.snapshot()
        with self.assertRaises(KeyError):
            tool.apply_palette(self.root)
        self.assertEqual(self.snapshot(), before)

    def test_palette_write_failure_rolls_back_all_files(self):
        self.palette_edit()
        before = self.snapshot()
        original = tool.write_atomic
        failed = False
        def fail_once(path, data):
            nonlocal failed
            if path.name == 'main.palette.json' and not failed:
                failed = True
                raise OSError('injected disk failure')
            return original(path, data)
        with patch.object(tool, 'write_atomic', side_effect=fail_once):
            with self.assertRaises(OSError):
                tool.apply_palette(self.root)
        self.assertTrue(failed)
        self.assertEqual(self.snapshot(), before)
        self.assertFalse((self.root / '.ssa-transaction').exists())

    def test_interrupted_transaction_blocks_mutation_and_recovers(self):
        path = self.root / 'images/wall.png'
        before = path.read_bytes()
        journal = self.root / '.ssa-transaction'
        journal.mkdir()
        (journal / '0').write_bytes(before)
        (journal / 'journal.json').write_bytes(tool.dump({'images/wall.png':'0'}))
        path.write_bytes(b'interrupted')
        self.invalid()
        with self.assertRaises(ValueError):
            tool.new_image(self.root, 'other', 1, 1, False)
        tool.recover(self.root)
        self.assertEqual(path.read_bytes(), before)
        self.assertEqual(tool.validate(self.root)['errors'], [])

    def test_manifest_capabilities_dependencies_and_overrides_reject(self):
        path = self.root / 'mod.json'
        original = path.read_bytes()
        for fields in ({'requiredCapabilities':['missing']},{'dependencies':[{'id':'missing'}]},
                       {'overrides':{'base:missing':'audit:missing'}},{'unknown':True},{'version':True}):
            with self.subTest(fields=fields):
                path.write_bytes(original)
                self.edit('mod.json', **fields)
                self.invalid()

    def test_malformed_definition_numbers_and_png_return_diagnostics(self):
        path = self.root / 'definitions/material/wall.material.json'
        original = path.read_bytes()
        for fields in ({'format':17}, {'version':True}, {'worldUnitsPerTexel':10**400}):
            with self.subTest(fields=str(fields)[:40]):
                path.write_bytes(original)
                self.edit(str(path.relative_to(self.root)), **fields)
                self.invalid()
        path.write_bytes(original)
        colors = tool.read_json(self.root / 'definitions/palette/main.palette.json')['colors']
        (self.root / 'images/wall.png').write_bytes(png.SIGNATURE + png.chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,3,0,0,0)) + png.chunk(b'PLTE',png.palette_bytes(colors)) + png.chunk(b'IDAT',b'bad-zlib') + png.chunk(b'IEND',b''))
        self.invalid()

    def test_nested_campaign_animation_and_collision_references(self):
        rel = tool.add(self.root, 'campaign', 'test')
        self.edit(rel, entryMap='audit:map/first', maps=['audit:map/missing'])
        self.invalid()
        self.edit(rel, maps=['audit:map/first'])
        sprite = tool.add(self.root, 'sprite', 'test')
        self.edit(sprite, image='images/wall.png')
        animation = tool.add(self.root, 'animation', 'test')
        self.edit(animation, sprite='audit:sprite/test', sequences={'idle':{'frames':[{'frame':'missing','ticks':1}]}})
        self.invalid()
        self.edit(animation, sequences={'idle':{'frames':[{'frame':'idle','ticks':1}]}})
        obj = tool.add(self.root, 'object', 'test')
        self.edit(obj, sprite='audit:sprite/test', collision={'shape':'cylinder','radius':-1,'height':16})
        self.invalid()

    def test_panels_illustrations_font_and_timing(self):
        for kind, fields in (
            ('cutscene', {'palette':'audit:palette/main','panels':[{'image':'../missing.png','durationMs':-1}]}),
            ('netricsa', {'illustrations':['missing.png']}),
            ('font', {'image':'images/wall.png','glyphs':{'A':{'rect':[-1,-1,9999,9999],'advance':-3}}}),
            ('effect', {'lifetimeTicks':-0.5})):
            with self.subTest(kind=kind):
                self.edit(tool.add(self.root,kind,'test'), **fields)
                errors = tool.validate(self.root)['errors']
                self.assertTrue(any('audit:'+kind+'/test' in e or kind+'.json' in e for e in errors), errors)

    def test_map_required_coordinates_proxies_and_trigger(self):
        path = self.root / 'maps/first.udmf'
        source = map_source.read_source(path.read_bytes())
        for old,new in (('x = 0;', ''), ('"SSA008"','"NOT_A_COLOR"'),
                        ('blocking = true;', 'blocking = true; user_ssa_trigger = "audit:missing";')):
            with self.subTest(old=old):
                path.write_bytes(map_source.encode_source(source.replace(old,new,1)))
                self.invalid()

    def test_wrong_case_mip_and_transparency_assertion(self):
        rel = 'definitions/material/wall.material.json'
        self.edit(rel, mips=['images/WALL.png'])
        self.invalid()
        tool.new_image(self.root,'masked',2,2,True)
        self.edit(rel, mips=[], image='images/masked.png', opacity={'mode':'masked','transparentIndex':99})
        self.invalid()

    def test_positioned_stereo_sound_rejected(self):
        with wave.open(str(self.root / 'test.wav'),'wb') as stream:
            stream.setnchannels(2); stream.setsampwidth(2); stream.setframerate(44100); stream.writeframes(bytes(16))
        rel = tool.add(self.root,'sound','test')
        self.edit(rel, sample='test.wav', spatial='mono')
        self.invalid()
        self.edit(rel, spatial='none')
        self.assertEqual(tool.validate(self.root)['errors'], [])

    def test_zip_source_rejects_wad_and_duplicate_entries(self):
        with self.assertRaises(ValueError):
            map_source.read_zip(b'PWAD'+bytes(40))
        data = io.BytesIO()
        with zipfile.ZipFile(data,'w') as archive:
            archive.writestr('MAP01',b''); archive.writestr('TEXTMAP',map_source.room()); archive.writestr('ENDMAP',b''); archive.writestr('extra',b'')
        with self.assertRaises(ValueError):
            map_source.read_zip(data.getvalue())
