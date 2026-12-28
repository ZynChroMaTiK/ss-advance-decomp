import io, json, struct, sys, tempfile, unittest, zipfile
from pathlib import Path
from unittest.mock import patch
sys.path[:0] = [str(Path(__file__).resolve().parents[1] / 'backend')]
import bounded_zip, mod_browser, package_resolver, source_mod, ssa_tool as tool
from campaign_fixtures import campaign
from texture_fixtures import ROM


class InputLimitsTests(unittest.TestCase):
    def test_unsupported_zip_features_isolated(self):
        with tempfile.TemporaryDirectory() as temp:
            work=Path(temp);mods=work/'mods';mods.mkdir()
            campaign(work/'source');tool.pack(work/'source',mods/'good.gro')
            for i,(version,flags,local_only) in enumerate(((20,32,False),(20,64,False),(99,0,False),(20,32,True))):
                path=mods/f'bad-{i}.gro'
                with zipfile.ZipFile(path,'w') as archive:archive.writestr('mod.json','{}')
                data=bytearray(path.read_bytes());central=data.index(b'PK\x01\x02')
                struct.pack_into('<HH',data,4,version,flags)
                if not local_only:struct.pack_into('<HH',data,central+6,version,flags)
                path.write_bytes(data)
                with self.assertRaises(ValueError):source_mod.prepare(path,ROM,work/'cache')
                with self.assertRaises(ValueError):tool.unpack(path,work/f'import-{i}')
            catalogue=mod_browser.discover(mods,ROM,work/'cache')
            self.assertEqual(struct.unpack_from('<II',catalogue,8),(5,1))

    def test_metadata_gate_precedes_zipfile_even_with_forged_count(self):
        data = io.BytesIO()
        with zipfile.ZipFile(data, 'w') as archive:
            for i in range(5): archive.writestr(str(i), b'')
        for forged in (False, True):
            raw = bytearray(data.getvalue())
            if forged: struct.pack_into('<HH', raw, len(raw) - 14, 1, 1)
            with patch.object(zipfile, 'ZipFile', side_effect=AssertionError('metadata allocated')):
                with self.assertRaises(ValueError):
                    with bounded_zip.open_zip(bytes(raw), 3, 10000): pass

    def test_legal_comments_and_nested_json_string_characters(self):
        data = io.BytesIO()
        with zipfile.ZipFile(data, 'w') as archive:
            archive.comment = b'author notes';archive.writestr('a', b'payload')
        with bounded_zip.open_zip(data.getvalue(), 1, 10000) as archive:
            self.assertEqual(archive.read('a'), b'payload')
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / 'json'
            value = {'text': '[{' * 1000 + '\\"'}
            path.write_text(json.dumps(value), encoding='utf-8')
            self.assertEqual(tool.read_json(path), value)
            path.write_text('[' * 65 + '0' + ']' * 65)
            with self.assertRaisesRegex(ValueError, 'nesting'): tool.read_json(path)

    def test_bad_sources_isolated_and_direct_prepare_rejects(self):
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp);mods = work / 'mods';mods.mkdir()
            source = work / 'source';campaign(source);tool.pack(source, mods / 'good.gro')
            nested = mods / 'nested.gro'
            with zipfile.ZipFile(nested, 'w') as archive:
                archive.writestr('mod.json', '[' * 20000 + '0' + ']' * 20000)
            broken = mods / 'broken.gro'
            with zipfile.ZipFile(broken, 'w', compression=zipfile.ZIP_DEFLATED) as archive:
                archive.writestr('mod.json', b'{}')
            raw = bytearray(broken.read_bytes());raw[30 + len('mod.json')] = 7;broken.write_bytes(raw)
            for path in (nested, broken):
                with self.assertRaises(ValueError): source_mod.prepare(path, ROM, work / 'cache')
            data = mod_browser.discover(mods, ROM, work / 'cache')
            self.assertEqual(struct.unpack_from('<II', data, 8), (3, 1))
            self.assertIn(b'invalid ZIP', data);self.assertIn(b'JSON nesting', data)


if __name__ == '__main__': unittest.main()
