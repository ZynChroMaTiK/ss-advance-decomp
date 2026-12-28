import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import flat_mod
import map_source
import campaign_compiler
import source_mod
from campaign_fixtures import campaign


class FlatModTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.base=Path(self.temp.name)
        self.root=self.base/'source';self.campaign=campaign(self.root)
    def tearDown(self):self.temp.cleanup()
    def files(self):
        return {p.relative_to(self.root).as_posix():p.read_bytes() for p in self.root.rglob('*') if p.is_file()}
    def legacy(self):
        entries=self.files()
        for name in ('first','second'):
            rel=f'definitions/map/{name}.map.json';obj=tool.read_json(self.root/rel)
            old=obj['sourceMap'];new=old.replace('.udmf','.zip')
            entries[new]=map_source.make_zip(entries.pop(old).decode());obj['sourceMap']=new;entries[rel]=tool.dump(obj)
        resources={name.removeprefix('resources/'):entries.pop(name) for name in list(entries) if name.startswith('resources/')}
        entries['resources.zip']=tool.zip_bytes(resources)
        return entries
    def test_new_sources_and_legacy_roundtrip_preserve_compiled_content(self):
        original=self.files();self.assertFalse(any(p.endswith('.zip') for p in original))
        expected=campaign_compiler.compile_campaign(self.root,self.campaign,tool)
        archive=self.base/'mod.gro';backup=self.base/'backup.gro'
        tool.write_source_zip(archive,self.legacy());before=archive.read_bytes()
        flat_mod.flatten(archive,tool,backup)
        self.assertEqual(backup.read_bytes(),before)
        with zipfile.ZipFile(archive) as z:
            self.assertFalse(any(p.endswith(flat_mod.ARCHIVES) for p in z.namelist()))
            self.assertEqual(z.read('maps/first.udmf'),original['maps/first.udmf'])
        stage,_=source_mod.snapshot(archive,self.base/'check')
        self.assertEqual(campaign_compiler.compile_campaign(stage,self.campaign,tool),expected)
        after=archive.read_bytes();flat_mod.flatten(archive,tool)
        self.assertEqual(archive.read_bytes(),after)
    def test_conflicts_and_unknown_archives_do_not_mutate_source(self):
        for extra in ({'maps/first.udmf':b'conflicting user text'}, {'maps/FIRST.udmf':b'case alias collision'},
                      {'notes/keep.zip':tool.zip_bytes({'notes.txt':b'keep'})}):
            archive=self.base/'mod.gro';entries=self.legacy();entries.update(extra);tool.write_source_zip(archive,entries)
            before=archive.read_bytes()
            with self.assertRaises(ValueError):flat_mod.flatten(archive,tool)
            self.assertEqual(archive.read_bytes(),before)
    def test_concurrent_source_edit_is_preserved(self):
        archive=self.base/'mod.gro';tool.write_source_zip(archive,self.legacy())
        canonical=flat_mod.canonical_entries;replacement=tool.zip_bytes(self.files())
        def changed(entries,backend):
            result=canonical(entries,backend);archive.write_bytes(replacement);return result
        with patch.object(flat_mod,'canonical_entries',side_effect=changed):
            with self.assertRaisesRegex(ValueError,'changed during migration'):flat_mod.flatten(archive,tool)
        self.assertEqual(archive.read_bytes(),replacement)
    def test_failed_publication_keeps_archive(self):
        archive=self.base/'mod.gro';tool.write_source_zip(archive,self.legacy());before=archive.read_bytes()
        with patch.object(tool,'write_source_zip',side_effect=OSError('publication failed')):
            with self.assertRaises(OSError):flat_mod.flatten(archive,tool)
        self.assertEqual(archive.read_bytes(),before)
    def test_export_automatically_flattens_legacy_folder(self):
        entries=self.legacy();legacy=self.base/'legacy';legacy.mkdir()
        for name,data in entries.items():tool.write_atomic(legacy/name,data)
        archive=self.base/'mod.gro';tool.pack(legacy,archive)
        with zipfile.ZipFile(archive) as z:self.assertFalse(any(p.endswith(flat_mod.ARCHIVES) for p in z.namelist()))
        self.assertTrue((legacy/'maps/first.zip').exists())
    def test_raw_map_limits_and_legacy_compatibility(self):
        text=map_source.room()
        self.assertEqual(map_source.read_source(map_source.encode_source(text)),text)
        self.assertEqual(map_source.read_source(map_source.make_zip(text)),text)
        for bad in (b'\xff',b' '*((8<<20)+1),b'PKbad'):
            with self.assertRaises(ValueError):map_source.read_source(bad)


if __name__=='__main__':unittest.main()
