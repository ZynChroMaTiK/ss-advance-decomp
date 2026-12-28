import copy,io,json,os,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import profile_editor as editor,ssa_tool as tool,package_resolver as resolver
from sprite_editor import source_files
from link_fixtures import linked


class ProfileEditorTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name);self.profile=linked(self.work)
        self.model=self.work/'model.zip';self.request=self.work/'state.bin';self.output=self.work/'result.zip'
    def open(self,profile=None):
        editor.inspect(profile or self.profile,self.model,tool)
        with zipfile.ZipFile(self.model) as z:return editor.unpack(z.read('state.bin'))
    def run_edit(self,state,mode='check',profile=None,output=None):
        self.request.write_bytes(editor.pack(state));result=editor.edit(profile or self.profile,self.request,tool,mode,output or self.output)
        if mode=='save':return result
        with zipfile.ZipFile(output or self.output) as z:return editor.unpack(z.read('state.bin')),result,{n:z.read(n) for n in z.namelist()}
    def conflict(self):
        tool.init(self.work/'other','other');path=self.work/'other/mod.json';m=tool.read_json(path)
        m.update(dependencies=[{'id':'campaign','release':'0.1.0'}],overrides={'campaign:material/wall':'other:material/wall'});path.write_bytes(tool.dump(m))
        state=self.open();state['tables']['packages'].insert(0,['other']);return state

    def test_scan_readonly_and_full_compilation_explicit_winner(self):
        before={n:source_files(self.work/n) for n in ('campaign','patch')};state=self.conflict()
        scan,report,files=self.run_edit(state,'scan');self.assertEqual(scan['review'],editor.ZERO)
        self.assertIn(b'campaign:campaign/main',files['campaigns.txt']);self.assertIn('requires campaign 0.1.0',report)
        with self.assertRaisesRegex(ValueError,'ambiguous'):self.run_edit(scan)
        state['tables']['winners']=[['campaign:material/wall','patch:material/wall']]
        reviewed,report,_=self.run_edit(state);self.assertNotEqual(reviewed['review'],editor.ZERO);self.assertIn('Linked package order:',report)
        self.run_edit(reviewed,'save');self.assertEqual(self.open()['tables'],state['tables'])
        entries,lock,_=resolver.build(self.profile,tool);self.assertEqual(lock['overrides'],dict(state['tables']['winners']))
        with zipfile.ZipFile(io.BytesIO(entries['maps/000.zip'])) as z:self.assertEqual(z.read('scene.bin')[-4096:],bytes([7])*4096)
        for n,files in before.items():self.assertEqual(files,source_files(self.work/n))

    def test_new_create_and_archive_sources(self):
        profile=self.work/'new.json';state=self.open(profile);self.assertFalse(profile.exists())
        for n in ('patch','campaign'):tool.write_zip(self.work/(n+'.gro'),source_files(self.work/n))
        state['tables']['packages']=[['patch.gro'],['campaign.gro']];state['tables']['fields'][0][1]='campaign:campaign/main'
        reviewed,_,_=self.run_edit(state,profile=profile);self.assertFalse(profile.exists());self.run_edit(reviewed,'save',profile)
        self.assertEqual(self.open(profile)['tables'],state['tables']);self.assertEqual(resolver.build(profile,tool)[0],resolver.build(self.profile,tool)[0])

    def test_noop_retains_raw_bytes_and_scan_cannot_save(self):
        self.profile.write_text(json.dumps(tool.read_json(self.profile),indent=4)+'\n\n');before=self.profile.read_bytes();state=self.open()
        with self.assertRaisesRegex(ValueError,'Validate again'):self.run_edit(state,'save')
        reviewed,_,_=self.run_edit(state);self.run_edit(reviewed,'save');self.assertEqual(before,self.profile.read_bytes())

    def test_review_binds_profile_candidate_and_all_source_bytes(self):
        # Compiler behavior is covered above; exercise all freshness boundaries without recompiling each mutation.
        with patch.object(editor,'compile_frozen',return_value={'order':['campaign','patch'],'overrides':{}}):
            reviewed,_,_=self.run_edit(self.open());before=self.profile.read_bytes()
            changed=copy.deepcopy(reviewed);changed['tables']['packages'].reverse()
            with self.assertRaisesRegex(ValueError,'Validate again'):self.run_edit(changed,'save')
            (self.work/'patch/notes.txt').write_text('even unused source edits invalidate review')
            with self.assertRaisesRegex(ValueError,'Validate again'):self.run_edit(reviewed,'save')
            reviewed,_,_=self.run_edit(self.open());self.profile.write_bytes(before+b' ')
            with self.assertRaisesRegex(ValueError,'reopen'):self.run_edit(reviewed,'save')

    def test_edit_during_compilation_is_rejected_without_publication(self):
        state=self.open();before=self.profile.read_bytes()
        def changed(*_):
            (self.work/'patch/notes.txt').write_text('changed during compilation');return {'order':['campaign','patch'],'overrides':{}}
        with patch.object(editor,'compile_frozen',side_effect=changed),self.assertRaisesRegex(ValueError,'during validation'):self.run_edit(state)
        self.assertEqual(before,self.profile.read_bytes());self.assertFalse(self.output.exists())

    def test_profile_changed_during_final_source_recheck(self):
        state=self.open();collect=editor.collect;calls=0
        def changed(*args):
            nonlocal calls
            result=collect(*args);calls+=1
            if calls==2:self.profile.write_bytes(self.profile.read_bytes()+b' ')
            return result
        with patch.object(editor,'collect',side_effect=changed),self.assertRaisesRegex(ValueError,'reopen'):self.run_edit(state,'scan')
        self.assertFalse(self.output.exists())

    def test_source_and_profile_output_protection(self):
        state=self.open();before=source_files(self.work/'patch')
        for output in (self.profile,self.work/'patch/mod.json',self.work/'campaign/new.zip'):
            with self.subTest(output=output),self.assertRaises(ValueError):self.run_edit(state,'scan',output=output)
        # Removed original inputs remain protected from scan output writes.
        state['tables']['packages']=[['campaign']]
        with self.assertRaises(ValueError):self.run_edit(state,'scan',output=self.work/'patch/mod.json')
        state=self.open(self.work/'patch/profile.json');state['tables']['packages']=[['.']]
        with self.assertRaisesRegex(ValueError,'outside'):self.run_edit(state,'scan',self.work/'patch/profile.json')
        self.assertEqual(before,source_files(self.work/'patch'))

    def test_duplicate_paths_targets_invalid_winners_and_fields(self):
        state=self.open();state['tables']['packages']+=[['./patch']]
        with self.assertRaisesRegex(ValueError,'duplicate'):self.run_edit(state,'scan')
        for rows in ([['campaign:material/wall','patch:material/absent']], [['absent:material/wall','patch:material/wall']], [['campaign:material/wall','patch:material/wall']]*2):
            state=self.open();state['tables']['winners']=rows
            with self.assertRaises(ValueError):self.run_edit(state)
        state=self.open();state['tables']['fields'][0][0]='version'
        with self.assertRaisesRegex(ValueError,'fields'):self.run_edit(state,'scan')

    def test_repair_missing_inputs_scan_without_full_compile(self):
        obj=tool.read_json(self.profile);obj['packages']=['missing'];self.profile.write_bytes(tool.dump(obj));state=self.open()
        state['tables']['packages']=[['patch'],['campaign']]
        with patch.object(editor,'compile_frozen',side_effect=AssertionError('scan must not compile')):
            _,report,_=self.run_edit(state,'scan');self.assertIn('Scan only',report)
        self.assertEqual(tool.read_json(self.profile),obj)

    def test_create_only_and_existing_publication_failure(self):
        path=self.work/'new.json'
        def occupied(src,dst):Path(dst).write_bytes(b'other owner');raise FileExistsError('occupied')
        with patch.object(editor.os,'link',side_effect=occupied),self.assertRaises(FileExistsError):editor.publish(path,b'new',tool,True)
        self.assertEqual(path.read_bytes(),b'other owner');self.assertFalse(list(self.work.glob('.ssa-profile-*')))
        before=self.profile.read_bytes()
        with patch.object(tool,'write_atomic',side_effect=OSError('injected')),self.assertRaises(OSError):editor.publish(self.profile,b'new',tool,False)
        self.assertEqual(before,self.profile.read_bytes())

    def test_private_codec_and_bounds(self):
        state=self.open();raw=editor.pack(state);self.assertEqual(editor.unpack(raw),state)
        for data in (raw[:-1],raw+b'x',b'x'+raw[1:],raw[:72]+struct.pack('<I',1025)+raw[76:],b'x'*(editor.MAX_STATE+1)):
            with self.subTest(length=len(data)),self.assertRaises(ValueError):editor.unpack(data)
        for key,rows in [('packages',[['x']]*17),('winners',[['x','y']]*4097),('fields',[['campaign','x'*1025]])]:
            bad=copy.deepcopy(state);bad['tables'][key]=rows
            with self.assertRaises(ValueError):editor.pack(bad)
        bad=copy.deepcopy(state);bad['tables']['packages']=[['path\nnew']]
        with self.assertRaises(ValueError):editor.pack(bad)
        with patch.object(editor,'MAX_REPORT',20),self.assertRaisesRegex(ValueError,'report limits'):self.run_edit(state,'scan')

    def test_reparse_point_rejection(self):
        source=self.work/'patch';original=Path.lstat
        def reparse(p,*args,**kwargs):
            result=original(p,*args,**kwargs)
            if p==source:
                class Reparse:st_file_attributes=0x400;st_mode=result.st_mode
                return Reparse()
            return result
        with patch.object(Path,'lstat',reparse),self.assertRaisesRegex(ValueError,'reparse'):self.run_edit(self.open(),'scan')

    def test_scan_registry_and_declaration_bounds(self):
        state=self.open();path=self.work/'patch/mod.json';original=tool.read_json(path)
        for field in ('assets','overrides'):
            value=copy.deepcopy(original);value[field]={f'patch:item/{n}':'definitions/material/wall.material.json' for n in range(4097)}
            path.write_bytes(tool.dump(value))
            with self.subTest(field=field),self.assertRaisesRegex(ValueError,'4096 rows'):self.run_edit(state,'scan')
        path.write_bytes(tool.dump(original))

if __name__=='__main__':unittest.main()
