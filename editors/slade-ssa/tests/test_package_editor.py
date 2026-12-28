import copy,struct,subprocess,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import package_editor as editor,ssa_tool as tool,runtime_mod
from sprite_editor import source_files
from catalog import TEMPLATES,SUPPORTED_DEFINITIONS
from campaign_fixtures import campaign


class PackageEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.root=self.work/'source'
        self.identity=campaign(self.root);self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def changed(self,source=None):
        state=self.open(source);state['tables']['fields'][1][1]='Edited package';state['tables']['fields'][2][1]='2.3.4';return state

    def test_folder_and_gro_only_metadata_changes_and_reopens(self):
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,True);self.assertEqual(before,source_files(source))
            self.save(state,source);after=source_files(source);self.assertEqual(set(before),set(after))
            self.assertEqual({n for n in before if before[n]!=after[n]},{'mod.json'})
            old=tool.parse_json(before['mod.json'].decode());new=tool.parse_json(after['mod.json'].decode())
            self.assertEqual(new,dict(old,title='Edited package',release='2.3.4'));self.assertEqual(state['tables'],self.open(source)['tables'])

    def test_noop_preserves_exact_manifest_bytes_and_sparse_metadata(self):
        path=self.root/'mod.json';m=tool.read_json(path);path.write_text(__import__('json').dumps(m,separators=(',',':'))+'\n\n')
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))

    def test_runtime_metadata_bounds_and_local_draft_repair(self):
        for key,index,values in [('title',1,('', 'x'*128, 'caf\u00e9')),('release',2,('', '01.2.3','1.2','1.2.3-beta','1.2.1000000','1.-2.3'))]:
            for value in values:
                state=self.changed();state['tables']['fields'][index][1]=value;before=source_files(self.root)
                with self.subTest(key=key,value=value),self.assertRaises(ValueError):self.save(state)
                self.assertEqual(before,source_files(self.root))
        path=self.root/'mod.json';m=tool.read_json(path);m.update(title='',release='draft');tool.write_atomic(path,tool.dump(m))
        state=self.changed();state['tables']['fields'][1][1]='~'*127;state['tables']['fields'][2][1]='999999.999999.999999';self.save(state)

    def test_package_id_and_protocol_properties_cannot_change(self):
        for field,value in [('path','definitions/map/first.map.json'),('kind','exit')]:
            state=self.changed();state[field]=value
            with self.assertRaises(ValueError):self.save(state)
        for index,col,value in [(0,1,'renamed'),(1,0,'assets')]:
            state=self.changed();state['tables']['fields'][index][col]=value
            with self.assertRaises(ValueError):self.save(state)

    def test_linked_metadata_and_original_bindings_preserved(self):
        path=self.root/'mod.json';m=tool.read_json(path)
        m.update(dependencies=[{'id':'basepack','release':'0.1.0'}],requiredCapabilities=['indexed-world-v1'],overrides={'basepack:material/wall':'campaign:material/wall'})
        tool.write_atomic(path,tool.dump(m));self.save(self.changed());new=tool.read_json(path)
        self.assertEqual(new,dict(m,title='Edited package',release='2.3.4'))
        # Metadata changes preserve registered audio mappings without decoding payloads.
        m.update(dependencies=[],requiredCapabilities=[],overrides={},soundtrack={'music/110':'campaign:music/intro'})
        m['assets']['campaign:music/intro']='definitions/music/intro.music.json'
        tool.write_atomic(self.root/m['assets']['campaign:music/intro'],tool.dump(tool.definition('music','campaign','intro')))
        tool.write_atomic(path,tool.dump(m));self.save(self.changed());self.assertEqual(tool.read_json(path),dict(m,title='Edited package',release='2.3.4'))

    def test_stale_during_validation_and_publication_failures(self):
        state=self.changed();(self.root/'notes.txt').write_text('external edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.changed(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))

    def test_ipc_limits_truncation_trailing_data_and_output_protection(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537,data[:40]+struct.pack('<I',0xffffffff)+data[44:]):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for mutate in (lambda s:s['tables']['fields'].append(['extra','']),lambda s:s['tables']['fields'][1].__setitem__(1,'x'*1025),lambda s:s['tables']['fields'][1].__setitem__(1,'a\0b')):
            bad=copy.deepcopy(state);mutate(bad)
            with self.assertRaises(ValueError):editor.pack(bad)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,self.root/'model.zip',tool)
        packed=self.work/'source.gro';tool.pack(self.root,packed);before=packed.read_bytes()
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(packed,packed,tool)
        self.assertEqual(before,packed.read_bytes())

    def test_supported_menu_catalog_keeps_all_legacy_templates(self):
        self.assertEqual(set(SUPPORTED_DEFINITIONS),{'animation','campaign','cutscene','emitter','enemy','family','material','music','object','pickup','sky','sound','sprite'})
        for command,expected in [('supported-catalog',SUPPORTED_DEFINITIONS),('catalog',sorted(TEMPLATES))]:
            run=subprocess.run([sys.executable,str(Path(tool.__file__)),command],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr);self.assertEqual(run.stdout.splitlines(),list(expected))
        tool.add(self.root,'script','legacy');tool.add(self.root,'netricsa','legacy')
        self.save(self.changed());self.assertTrue((self.root/'definitions/script/legacy.script.json').is_file())


if __name__=='__main__':unittest.main()
