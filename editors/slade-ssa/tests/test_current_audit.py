"""Failure/retry regressions for the second implementation audit."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
import ssa_tool as tool
import map_source
from catalog import schema, validate_shape


class CurrentAuditTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name) / 'project'
        tool.init(self.root, 'audit')
        tool.new_map(self.root, 'first')

    def tearDown(self):
        self.temp.cleanup()

    def snapshot(self):
        return {p.relative_to(self.root).as_posix():p.read_bytes() for p in self.root.rglob('*') if p.is_file()}

    def edit(self, rel, **fields):
        path = self.root / rel
        obj = tool.read_json(path)
        obj.update(fields)
        path.write_bytes(tool.dump(obj))

    def assertValid(self):
        self.assertEqual(tool.validate(self.root)['errors'], [])

    def assertInvalid(self):
        self.assertTrue(tool.validate(self.root)['errors'])

    def test_generated_definition_paths_rejected_without_mutation(self):
        rel = tool.add(self.root, 'locale', 'test')
        original = tool.manifest(self.root)
        for target in ('resources.zip','RESOURCES.ZIP','resources/family/main.zip','Resources/author.json',
                       'authoring-index.json','.ssa-transaction/0','schemas/map.schema.json','.vscode/settings.json'):
            with self.subTest(target=target):
                m = json.loads(tool.dump(original))
                m['assets']['audit:locale/test'] = target
                tool.save_manifest(self.root,m)
                before = self.snapshot()
                self.assertInvalid()
                with self.assertRaisesRegex(ValueError,'reserved'):
                    tool.refresh_resources(self.root)
                self.assertEqual(before,self.snapshot())
        tool.save_manifest(self.root,original)
        self.assertTrue((self.root/rel).exists())
        self.assertValid()

    def test_generated_payload_paths_rejected_before_refresh(self):
        for field, value in (('sourceMap','resources.zip'), ('sourceMap','Resources/family/main.zip')):
            self.edit('definitions/map/first.map.json', **{field:value})
            before = self.snapshot()
            self.assertInvalid()
            with self.assertRaisesRegex(ValueError,'reserved'):
                tool.refresh_resources(self.root)
            self.assertEqual(before,self.snapshot())

    def test_recover_preparation_without_journal(self):
        before = self.snapshot()
        journal = self.root / tool.TRANSACTION
        journal.mkdir()
        (journal/'0').write_bytes(b'backup not yet published')
        self.assertInvalid()
        tool.recover(self.root)
        self.assertEqual(before,self.snapshot())
        tool.refresh_resources(self.root)
        self.assertValid()

    def test_cleanup_partial_failure_never_rolls_back_committed_data(self):
        target = self.root/'notes.txt'
        target.write_bytes(b'old')
        def partial_cleanup(path):
            self.assertEqual(path, self.root/tool.CLEANUP)
            (path/'journal.json').unlink()
            raise OSError('partial cleanup')
        with patch.object(tool.shutil,'rmtree',side_effect=partial_cleanup):
            with self.assertRaises(OSError):
                tool.commit_files(self.root,{target:b'committed'})
        self.assertEqual(target.read_bytes(),b'committed')
        self.assertInvalid()
        tool.recover(self.root)
        self.assertEqual(target.read_bytes(),b'committed')
        self.assertValid()

    def test_journal_publication_failure_does_not_write_targets(self):
        before = self.snapshot()
        original = tool.write_atomic
        def fail_metadata(path,data):
            if path.name == 'journal.json':
                raise OSError('metadata failure')
            original(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail_metadata):
            with self.assertRaises(OSError):
                tool.add(self.root,'locale','new')
        self.assertEqual(before,self.snapshot())
        tool.add(self.root,'locale','new')
        self.assertValid()

    def test_failed_recovery_can_be_retried(self):
        target = self.root/'notes.txt'
        target.write_bytes(b'changed')
        journal = self.root/tool.TRANSACTION
        journal.mkdir()
        (journal/'0').write_bytes(b'old')
        (journal/'journal.json').write_bytes(tool.dump({'notes.txt':'0'}))
        with patch.object(tool,'write_atomic',side_effect=OSError('restore failure')):
            with self.assertRaises(OSError):
                tool.recover(self.root)
        self.assertTrue((journal/'0').exists())
        tool.recover(self.root)
        self.assertEqual(target.read_bytes(),b'old')
        self.assertValid()

    def test_creation_manifest_failure_rolls_back_and_allows_retry(self):
        for kind in ('locale','map'):
            before = self.snapshot()
            original = tool.write_atomic
            failed = False
            def fail_once(path,data):
                nonlocal failed
                if path.name == 'mod.json' and not failed:
                    failed = True
                    raise OSError('manifest failure')
                original(path,data)
            create = lambda: tool.new_map(self.root,'new') if kind == 'map' else tool.add(self.root,kind,'new')
            with patch.object(tool,'write_atomic',side_effect=fail_once):
                with self.assertRaises(OSError):
                    create()
            self.assertEqual(before,self.snapshot())
            create()
            self.assertValid()

    def test_map_serialization_failure_publishes_nothing(self):
        before = self.snapshot()
        with patch.object(tool,'encode_source',side_effect=OSError('serialization failure')):
            with self.assertRaises(OSError):
                tool.new_map(self.root,'new')
        self.assertEqual(before,self.snapshot())
        tool.new_map(self.root,'new')
        self.assertValid()

    def test_export_import_use_same_indexed_byte_limit(self):
        output = self.root.parent/'project.ssaproj'
        output.write_bytes(b'previous export')
        size = sum(map(len,self.snapshot().values()))
        with patch.object(tool,'MAX_PROJECT',size+1):
            with self.assertRaisesRegex(ValueError,'indexed archive exceeds'):
                tool.pack(self.root,output)
        self.assertEqual(output.read_bytes(),b'previous export')
        tool.pack(self.root,output)
        with zipfile.ZipFile(output) as archive:
            limit = sum(info.file_size for info in archive.infolist())
        with patch.object(tool,'MAX_PROJECT',limit):
            tool.pack(self.root,output)
            tool.unpack(output,self.root.parent/'restored')
        self.assertEqual(tool.validate(self.root.parent/'restored')['errors'],[])

    def test_select_valid_family_repairs_invalid_selection(self):
        rel = tool.add(self.root,'family','second')
        self.edit(rel,materials={'wall':'audit:material/wall'},aliases={'SSAWALL':'audit:material/wall'})
        m = tool.manifest(self.root)
        m['editor']['family'] = 'audit:family/missing'
        tool.save_manifest(self.root,m)
        self.assertInvalid()
        tool.refresh_resources(self.root,'audit:family/second')
        self.assertEqual(tool.manifest(self.root)['editor']['family'],'audit:family/second')
        self.assertValid()

    def test_map_field_types_bounds_and_degenerate_lines(self):
        text = map_source.room()
        for old,new in (('blocking = true;','blocking = "false";'),('type = 1;','type = true;'),
                        ('angle = 0;','angle = 0; height = 1e100;'),('angle = 0;','angle = 360;'),
                        ('"floor_relative"','"unknown"'),('y = 256;','y = 0;'),
                        ('lightlevel = 255;','lightlevel = true;')):
            with self.subTest(new=new), self.assertRaises(ValueError):
                map_source.parse(text.replace(old,new,1))
        map_source.parse(text.replace('angle = 0;','angle = 359; height = -32768;'))

    def test_refresh_updates_existing_project_schemas(self):
        target = self.root/'schemas/material.schema.json'
        target.write_bytes(b'{}')
        tool.refresh_resources(self.root)
        self.assertEqual(tool.read_json(target), schema('material'))
        self.assertValid()

    def test_schema_constraints_are_backend_constraints(self):
        rel = 'definitions/material/wall.material.json'
        for alpha in (-1,2,True,'1'):
            self.edit(rel,opacity={'mode':'blend','alpha':alpha})
            self.assertInvalid()
        for alpha in (0,0.5,1):
            self.edit(rel,opacity={'mode':'blend','alpha':alpha})
            self.assertValid()
        rel = tool.add(self.root,'cutscene','test')
        self.edit(rel,palette='audit:palette/main',panels=[{'text':'hello','subtitle':[],'durationMs':1}])
        self.assertInvalid()
        self.edit(rel,panels=[{'text':'hello','subtitle':'translated','durationMs':1}])
        self.assertValid()
        with self.assertRaisesRegex(ValueError,'unsupported schema keyword'):
            validate_shape({}, {'not':{}})

    def test_companion_placement_reference_types_and_identity(self):
        rel = 'definitions/map/first.map.json'
        marker = dict(id='start',kind='player',x=0,y=0,angle=0,height=0,elevation='floor_relative')
        self.edit(rel,placements=[marker])
        self.assertValid()
        for items in ([{'definition':'audit:object/missing'}],[marker,marker],
                      [{**marker,'kind':'object','definition':'audit:object/missing'}],
                      [{**marker,'kind':'object','definition':'audit:material/wall'}]):
            self.edit(rel,placements=items)
            self.assertInvalid()

    def test_unimplemented_execution_graphs_are_not_certified(self):
        behavior = tool.add(self.root,'behavior','test')
        script = tool.add(self.root,'script','test')
        self.assertValid()
        self.edit(behavior,initialState='missing',states={'idle':42})
        self.assertInvalid()
        self.edit(behavior,initialState='',states={})
        self.edit(script,actions=[{'opcode':'does-not-exist'}])
        self.assertInvalid()
        self.edit(script,actions=[])
        self.assertValid()


if __name__ == '__main__':
    unittest.main()
