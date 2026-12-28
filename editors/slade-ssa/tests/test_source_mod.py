import concurrent.futures
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import source_mod
import campaign_compiler
from campaign_fixtures import campaign
from link_fixtures import linked
from texture_fixtures import ROM

class SourceModTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name)
        self.root=self.work/'source with spaces';self.id=campaign(self.root);self.cache=self.work/'cache'
    def prepare(self,path=None):return source_mod.prepare(path or self.root,ROM,self.cache)
    def test_gro_is_editable_and_reuses_logical_source_cache(self):
        first=self.prepare();self.assertFalse(first['cacheHit'])
        packed=self.work/'editable.gro';tool.pack(self.root,packed)
        with zipfile.ZipFile(packed) as z:
            self.assertIn('mod.json',z.namelist());self.assertNotIn('authoring-index.json',z.namelist())
            entries={name:z.read(name) for name in z.namelist()}
        self.assertEqual(first['path'],self.prepare(packed)['path'])
        self.assertTrue(self.prepare(packed)['cacheHit'])
        # Save directly as an editor does, without a checksum-index update.
        m=json.loads(entries['mod.json']);m['title']='Edited archive';entries['mod.json']=tool.dump(m)
        tool.write_zip(packed,entries);changed=self.prepare(packed)
        self.assertFalse(changed['cacheHit']);self.assertNotEqual(changed['key'],first['key'])
        restored=self.work/'restored';tool.unpack(packed,restored)
        self.assertEqual(tool.manifest(restored)['title'],'Edited archive')
    def test_extension_rename_preserves_identity_and_legacy_loading(self):
        original=self.work/'legacy.ssm';tool.pack(self.root,original)
        first=self.prepare(original)
        renamed=original.with_suffix('.GRO');original.rename(renamed)
        second=self.prepare(renamed)
        self.assertTrue(second['cacheHit']);self.assertEqual(first['key'],second['key'])
        self.assertEqual(first['path'],second['path'])
        with zipfile.ZipFile(renamed,'a') as archive:archive.writestr('maps/',b'')
        self.assertEqual(first['key'],self.prepare(renamed)['key'])
        legacy=self.work/'again.ssm';legacy.write_bytes(renamed.read_bytes())
        tool.unpack(legacy,self.work/'legacy-restored')
        tool.unpack(renamed,self.work/'gro-restored')
        self.assertEqual(tool.manifest(self.work/'legacy-restored'),tool.manifest(self.work/'gro-restored'))
    def test_content_change_not_timestamp_drives_refresh(self):
        first=self.prepare();path=self.root/'images/wall.png'
        data=path.read_bytes();path.touch();self.assertTrue(self.prepare()['cacheHit'])
        manifest=self.root/'mod.json';obj=tool.read_json(manifest);obj['title']='Different'
        stamp=manifest.stat();manifest.write_bytes(tool.dump(obj))
        import os
        os.utime(manifest,ns=(stamp.st_atime_ns,stamp.st_mtime_ns))
        changed=self.prepare();self.assertFalse(changed['cacheHit']);self.assertNotEqual(first['key'],changed['key'])
        self.assertEqual(data,path.read_bytes())

    def test_warm_cache_never_stages_files_and_linked_sources_stay_frozen(self):
        archive=self.work/'warm.gro';tool.pack(self.root,archive)
        folder=self.work/'linked-warm';folder.mkdir();profile=linked(folder)
        for source in (archive,profile):
            expected=self.prepare(source)
            with patch.object(source_mod.tempfile,'TemporaryDirectory',side_effect=AssertionError('warm staging')):
                with patch.object(tool,'write_atomic',side_effect=AssertionError('warm write')):
                    result=self.prepare(source)
            self.assertTrue(result['cacheHit']);self.assertEqual(result['key'],expected['key'])
        with source_mod.frozen_source(archive,ROM,self.cache) as (target,compile_choice):
            with self.assertRaises(TypeError):target.files['mod.json']=b'{}'
            archive.write_bytes(b'editor changed the source')
            self.assertTrue(compile_choice()['cacheHit'])
        with self.assertRaises(ValueError):self.prepare(archive)
    def test_missing_corrupt_cache_and_compiler_changes(self):
        first=self.prepare();output=Path(first['path']);output.write_bytes(b'corrupt')
        self.assertFalse(self.prepare()['cacheHit']);self.assertTrue(self.prepare()['cacheHit'])
        output.unlink();self.assertFalse(self.prepare()['cacheHit'])
        with patch.object(source_mod,'compiler_digest',return_value='new-compiler'):
            self.assertNotEqual(first['key'],self.prepare()['key'])
    def test_invalid_edit_never_reuses_previous_build(self):
        first=self.prepare();digest=hashlib.sha256(Path(first['path']).read_bytes()).digest()
        (self.root/'maps/first.udmf').write_bytes(b'broken map')
        with self.assertRaises(ValueError):self.prepare()
        self.assertEqual(digest,hashlib.sha256(Path(first['path']).read_bytes()).digest())
    def test_frozen_session_survives_editor_change_but_next_load_rechecks(self):
        with source_mod.frozen_source(self.root,ROM,self.cache) as (target,compile_choice):
            original=tool.manifest(target)['title']
            (self.root/'mod.json').write_text('invalid editor save',encoding='utf-8')
            first=compile_choice();self.assertFalse(first['cacheHit'])
            self.assertEqual(tool.manifest(target)['title'],original)
            self.assertTrue(compile_choice()['cacheHit'])
        with self.assertRaises(ValueError):self.prepare()
    def test_linked_dependency_change_invalidates_cache(self):
        folder=self.work/'linked';folder.mkdir();profile=linked(folder)
        first=self.prepare(profile);self.assertTrue(self.prepare(profile)['cacheHit'])
        path=folder/'patch/mod.json';obj=tool.read_json(path);obj['title']='Changed dependency';path.write_bytes(tool.dump(obj))
        self.assertNotEqual(first['key'],self.prepare(profile)['key'])
        with self.assertRaises(ValueError):source_mod.prepare(profile,ROM,folder/'patch/cache')
        self.assertFalse((folder/'patch/cache').exists())
    def test_concurrent_requests_publish_one_complete_cache(self):
        original=campaign_compiler.compile_campaign
        with patch.object(campaign_compiler,'compile_campaign',wraps=original) as compile:
            with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
                results=list(pool.map(lambda _:self.prepare(),range(4)))
            self.assertEqual(compile.call_count,1)
        self.assertEqual(sum(not r['cacheHit'] for r in results),1)
        self.assertEqual(len({r['key'] for r in results}),1)
    def test_archive_paths_and_source_cache_separation(self):
        bad=self.work/'bad.gro'
        tool.write_zip(bad,{'../outside.json':b'{}','mod.json':(self.root/'mod.json').read_bytes()})
        with self.assertRaises(ValueError):self.prepare(bad)
        with self.assertRaises(ValueError):source_mod.prepare(self.root,ROM,self.root/'cache')
        self.assertFalse((self.root/'cache').exists())
    def test_editor_directory_entries(self):
        packed=self.work/'editor.gro';tool.pack(self.root,packed)
        expected=self.prepare(packed)
        with zipfile.ZipFile(packed,'a') as archive:archive.writestr('maps/',b'')
        self.assertEqual(expected['key'],self.prepare(packed)['key'])
        restored=self.work/'restored';tool.unpack(packed,restored)
        with zipfile.ZipFile(packed,'a') as archive:archive.writestr('../escape/',b'')
        with self.assertRaises(ValueError):self.prepare(packed)

if __name__=='__main__':unittest.main()
