import copy,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import declaration_editor as editor,ssa_tool as tool,package_resolver as resolver
from sprite_editor import source_files
from link_fixtures import linked


class DeclarationEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.profile=linked(self.work);self.root=self.work/'patch'
        m=tool.read_json(self.root/'mod.json');m.update(dependencies=[],requiredCapabilities=[],overrides={});(self.root/'mod.json').write_bytes(tool.dump(m))
        self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.model,tool)
        with zipfile.ZipFile(self.model) as z:return editor.unpack(z.read('state.bin'))
    def changed(self,source=None):
        state=self.open(source);state['tables']={'dependencies':[['campaign','0.1.0']], 'capabilities':[['indexed-world-v1']],
            'overrides':[['campaign:material/wall','patch:material/wall']]};return state
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def test_folder_gro_only_declarations_change(self):
        packed=self.work/'patch.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.assertIn('local declarations only',self.save(state,source,True));self.assertEqual(before,source_files(source))
            self.save(state,source);after=source_files(source);self.assertEqual(set(before),set(after));self.assertEqual({n for n in before if before[n]!=after[n]},{'mod.json'})
            m=tool.parse_json(before['mod.json'].decode());m.update(dependencies=[{'id':'campaign','release':'0.1.0'}],requiredCapabilities=['indexed-world-v1'],overrides={'campaign:material/wall':'patch:material/wall'})
            self.assertEqual(tool.parse_json(after['mod.json'].decode()),m);self.assertEqual(state['tables'],self.open(source)['tables'])
    def test_exact_versions_ids_duplicates_and_self(self):
        for rows in ([['campaign','01.0.0']],[['campaign','*']],[['campaign','1.2.1000000']],[['patch','0.1.0']], [['base','0.1.0']],[['UPPER','0.1.0']],[['campaign','0.1.0']]*2):
            state=self.changed();state['tables']['dependencies']=rows
            with self.subTest(rows=rows),self.assertRaises(ValueError):self.save(state)
    def test_capabilities_overrides_and_owned_types(self):
        for rows in ([['general-scripting-v1']],[['indexed-world-v1']]*2):
            state=self.changed();state['tables']['capabilities']=rows
            with self.assertRaises(ValueError):self.save(state)
        for rows in ([['base:material/wall','patch:material/wall']], [['campaign:material/wall','campaign:material/wall']],
                     [['campaign:material/wall','patch:material/absent']], [['patch:palette/main','patch:material/wall']],
                     [['campaign:material/wall','patch:material/wall']]*2,[['bad','patch:material/wall']],
                     [['campaign:material/wall','patch:material/wall'],['patch:material/wall','patch:palette/main']]):
            state=self.changed();state['tables']['overrides']=rows
            with self.subTest(rows=rows),self.assertRaises(ValueError):self.save(state)
    def test_shape_validation_and_readonly_identity(self):
        path=self.root/'definitions/material/wall.material.json';obj=tool.read_json(path);obj['worldUnitsPerTexel']='bad';path.write_bytes(tool.dump(obj))
        with self.assertRaises(ValueError):self.save(self.changed())
        for key,value in [('path','other.json'),('kind','package')]:
            state=self.open();state[key]=value
            with self.assertRaises(ValueError):self.save(state)
    def test_noop_and_remove_all_preserve_other_fields(self):
        path=self.root/'mod.json';path.write_bytes(path.read_bytes()+b'\n');before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))
        self.save(self.changed());state=self.open();state['tables']={k:[] for k in state['tables']};self.save(state)
        self.assertEqual(tool.read_json(path),tool.parse_json(before['mod.json'].decode()))
    def test_invalid_declarations_repair_without_discarding_assets(self):
        path=self.root/'mod.json';m=tool.read_json(path);m.update(dependencies=[{'id':'campaign','release':'draft'}],requiredCapabilities=['unsupported'],overrides={'campaign:material/wall':'patch:material/missing'});path.write_bytes(tool.dump(m))
        before=source_files(self.root);self.save(self.changed());after=source_files(self.root);self.assertEqual({n for n in before if before[n]!=after[n]},{'mod.json'})
    def test_stale_validation_and_failed_atomic_publication(self):
        state=self.changed();(self.root/'notes.txt').write_text('external')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'patch.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.changed(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(source_files(source),before)
    def test_original_mappings_preserved_and_incompatible_graph_rejected(self):
        tool.add(self.root,'music','original');path=self.root/'mod.json';m=tool.read_json(path);m['soundtrack']={'music/110':'patch:music/original'};path.write_bytes(tool.dump(m))
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))
        with self.assertRaisesRegex(ValueError,'cannot be linked'):self.save(self.changed())
        self.assertEqual(before,source_files(self.root))
    def test_private_bounds_and_output_protection(self):
        state=self.changed();raw=editor.pack(state);self.assertEqual(editor.unpack(raw),state)
        for bad in (raw[:-1],raw+b'x',b'x'+raw[1:],b'x'*(editor.MAX_STATE+1),raw[:40]+struct.pack('<I',1025)+raw[44:]):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for key,rows in [('dependencies',[['x','0.1.0']]*17),('overrides',[['x','y']]*4097),('capabilities',[['x']]*22),('overrides',[['x','z'*1025]])]:
            bad=copy.deepcopy(state);bad['tables'][key]=rows
            with self.assertRaises(ValueError):editor.pack(bad)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,self.root/'snapshot.zip',tool)
    def test_local_checks_defer_external_graph_validation(self):
        state=self.changed();state['tables']['dependencies']=[['campaign','2.0.0']];self.save(state)
        with self.assertRaisesRegex(ValueError,'release'):resolver.build(self.profile,tool)
        state=self.open();state['tables']['dependencies']=[['campaign','0.1.0']];state['tables']['overrides']=[['campaign:palette/main','patch:material/wall']];self.save(state)
        with self.assertRaisesRegex(ValueError,'type mismatch'):resolver.build(self.profile,tool)
    def test_folder_export_unpack_and_link_equivalence(self):
        self.save(self.changed());before=source_files(self.root);expected=resolver.build(self.profile,tool)[0]
        packed=self.work/'patch.gro';self.assertIn('Validate a build profile',tool.pack(self.root,packed));self.assertEqual(before,source_files(packed))
        restored=self.work/'restored';tool.unpack(packed,restored);self.assertEqual(before,source_files(restored))
        profile=tool.read_json(self.profile);profile['packages']=['patch.gro','campaign'];self.profile.write_bytes(tool.dump(profile));self.assertEqual(expected,resolver.build(self.profile,tool)[0])
        self.assertFalse(tool.validate_archive_source(restored)['runtimeReady'])
        with self.assertRaisesRegex(ValueError,'outside'):tool.pack(self.root,self.root/'bad.gro')
        (self.root/'nested.zip').write_bytes(b'draft nested archive')
        with self.assertRaisesRegex(ValueError,'flat files'):tool.pack(self.root,self.work/'nested.gro')

    def test_malformed_replacement_and_registry_bounds(self):
        path=self.root/'definitions/material/wall.material.json';obj=tool.read_json(path);obj['format']=42;path.write_bytes(tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'registered supported'):self.save(self.changed())
        path=self.root/'mod.json';m=tool.read_json(path);m['assets']={f'patch:item/{n}':'definitions/material/wall.material.json' for n in range(4097)};path.write_bytes(tool.dump(m))
        with self.assertRaisesRegex(ValueError,'4096'):self.open()

    def test_dependency_archive_failure_keeps_output_and_source(self):
        self.save(self.changed());before=source_files(self.root);output=self.work/'existing.gro';output.write_bytes(b'preserve destination')
        with patch.object(tool,'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):tool.pack(self.root,output)
        self.assertEqual(output.read_bytes(),b'preserve destination');self.assertEqual(source_files(self.root),before)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'changed during'):tool.pack(self.root,output)
        self.assertEqual(output.read_bytes(),b'preserve destination')

    def test_legacy_graph_import_and_invalid_draft_no_publication(self):
        self.save(self.changed());before=source_files(self.root);legacy=self.work/'legacy.ssaproj'
        tool.write_project_zip(legacy,before);restored=self.work/'legacy-restored';tool.unpack(legacy,restored);self.assertEqual(source_files(restored),before)
        bad=dict(before);rel='definitions/material/wall.material.json';obj=tool.parse_json(bad[rel].decode());obj['format']=42;bad[rel]=tool.dump(obj)
        archive=self.work/'bad.gro';tool.write_source_zip(archive,bad);target=self.work/'rejected'
        with self.assertRaises(ValueError):tool.unpack(archive,target)
        self.assertFalse(target.exists());self.assertFalse(list(self.work.glob('.ssa-import-*')))

if __name__=='__main__':unittest.main()
