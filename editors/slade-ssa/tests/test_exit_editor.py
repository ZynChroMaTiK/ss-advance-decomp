import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import exit_editor as editor,ssa_tool as tool,map_source,map_compiler,campaign_compiler
from campaign_fixtures import campaign
from sprite_editor import source_files


def fixture(root):
    identity=campaign(root);p=root/'maps/first.udmf';text=p.read_text()
    text='// sector { user_ssa_exit = "fake"; }\n'+text.replace('user_ssa_exit = "leave";','user_ssa_exit /* keep: } ; */ = "leave";')
    p.write_bytes(text.replace('\n','\r\n').encode());return identity


def geometry(data):
    result=map_source.parse(map_source.read_source(data))
    for row in result['sector']:row.pop('user_ssa_exit',None)
    return result


class ExitEditorTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';self.identity=fixture(self.root)
        self.path='definitions/map/first.map.json';self.model=self.work/'model.zip';self.request=self.work/'request.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def changed(self,source=None):
        state=self.open(source);state['tables']['fields'][1][1]='depart';state['tables']['fields'][2][1]='id:sector1';return state
    def detach(self):
        m=tool.manifest(self.root);m['assets'].pop(self.identity);tool.save_manifest(self.root,m)
    def test_folder_gro_two_file_save_geometry_and_wod_preserved(self):
        original=map_compiler.compile_map(self.root,'campaign:map/first',tool,campaign=True);packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,True);self.assertEqual(before,source_files(source));self.save(state,source)
            after=source_files(source);self.assertEqual(set(before),set(after));self.assertEqual({k for k in before if before[k]!=after[k]},{self.path,'maps/first.udmf'})
            self.assertEqual(geometry(before['maps/first.udmf']),geometry(after['maps/first.udmf']));old=tool.parse_json(before[self.path].decode());new=tool.parse_json(after[self.path].decode());self.assertEqual({k for k in old if old[k]!=new[k]},{'exits'})
            self.assertEqual(self.open(source)['tables'],state['tables'])
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            else:stage=source
            self.assertEqual(original,map_compiler.compile_map(stage,'campaign:map/first',tool,campaign=True));self.assertIn('campaign.bin',campaign_compiler.compile_campaign(stage,self.identity,tool))
    def test_noop_and_token_only_edits_preserve_comments_crlf(self):
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root));self.save(self.changed())
        changed=(self.root/'maps/first.udmf').read_bytes().decode()
        reverted=changed.replace(' user_ssa_exit = "depart"; ','',1).replace('/* keep: } ; */ = "";','/* keep: } ; */ = "leave";',1)
        self.assertEqual(reverted,before['maps/first.udmf'].decode())
    def test_enable_disable_unassigned_map(self):
        self.detach();state=self.open();state['tables']['fields'][0][1]='false';self.save(state)
        self.assertEqual(tool.read_json(self.root/self.path)['exits'],{});self.assertFalse(any(s.get('user_ssa_exit') for s in map_source.parse((self.root/'maps/first.udmf').read_text())['sector']))
        state=self.changed();state['tables']['fields'][0][1]='true';state['tables']['fields'][3][1]='end';self.save(state)
        self.assertEqual(tool.read_json(self.root/self.path)['exits'],{'depart':'end'})
    def test_route_conflicts_disabled_campaign_and_self_targets(self):
        for col,value in [(0,'false'),(3,'end'),(3,'campaign:map/first'),(3,'unknown:map/x'),(3,'campaign:material/wall')]:
            state=self.open();state['tables']['fields'][col][1]=value;before=source_files(self.root)
            with self.subTest(col=col,value=value),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(before,source_files(self.root))
        tool.add(self.root,'campaign','other');obj=tool.read_json(self.root/'definitions/campaign/main.campaign.json');obj.update(id='campaign:campaign/other',maps=['campaign:map/first']);tool.write_atomic(self.root/'definitions/campaign/other.campaign.json',tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'conflicts'):self.save(self.changed())
    def test_names_sectors_aliases_and_start_rejected(self):
        for col,values in [(1,['','UPPER','two exits','x'*65]),(2,['id:missing','index:1','id:sector0']),(0,['yes'])]:
            for value in values:
                state=self.open();state['tables']['fields'][col][1]=value
                with self.subTest(value=value),self.assertRaises(ValueError):self.save(state)
        p=self.root/'maps/first.udmf';text=p.read_text().replace('user_ssa_id = "sector1";','user_ssa_id = "sector1"; user_ssa_aliases = "6:merged";');p.write_text(text)
        state=self.changed();state['tables']['fields'][2][1]='id:merged';self.save(state);self.assertEqual(self.open()['tables']['fields'][2][1],'id:sector1')
    def test_shared_source_rejects_marker_edits_allows_target_only(self):
        tool.add(self.root,'map','copy');obj=tool.read_json(self.root/self.path);obj['id']='campaign:map/copy';tool.write_atomic(self.root/'definitions/map/copy.map.json',tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'shared'):self.save(self.changed())
        self.detach();state=self.open();state['tables']['fields'][3][1]='end';before=(self.root/'maps/first.udmf').read_bytes();self.save(state);self.assertEqual((self.root/'maps/first.udmf').read_bytes(),before)
    def test_legacy_source_zip_preserves_marker_and_geometry(self):
        text=(self.root/'maps/first.udmf').read_text();tool.write_atomic(self.root/'maps/legacy.zip',map_source.make_zip(text,'OLDMAP'))
        obj=tool.read_json(self.root/self.path);obj['sourceMap']='maps/legacy.zip';tool.write_atomic(self.root/self.path,tool.dump(obj));before=(self.root/'maps/legacy.zip').read_bytes()
        self.save(self.changed());after=(self.root/'maps/legacy.zip').read_bytes();self.assertEqual(geometry(before),geometry(after))
        with zipfile.ZipFile(self.root/'maps/legacy.zip') as archive:self.assertEqual(archive.namelist(),['OLDMAP','TEXTMAP','ENDMAP'])
    def test_stale_recheck_and_two_file_rollback(self):
        state=self.changed();tool.write_atomic(self.root/'notes.txt',b'external')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();real_plan=editor.plan
        def mutate(*args,**kw):
            value=real_plan(*args,**kw);tool.write_atomic(self.root/'notes.txt',b'during');return value
        with patch.object(editor,'plan',side_effect=mutate),self.assertRaisesRegex(ValueError,'changed during'):self.save(state)
        state=self.changed();before=source_files(self.root);real=tool.write_atomic;failed=False
        def fail(path,data):
            nonlocal failed
            if Path(path).name=='first.udmf' and not failed:
                self.assertNotEqual((self.root/self.path).read_bytes(),before[self.path]);failed=True;raise OSError('second file failure')
            return real(path,data)
        with patch.object(tool,'write_atomic',side_effect=fail),self.assertRaises(OSError):self.save(state)
        self.assertTrue(failed);self.assertEqual(before,source_files(self.root))
        packed=self.work/'source.gro';tool.pack(self.root,packed);state=self.changed(packed);before=packed.read_bytes()
        with patch.object(tool,'write_source_zip',side_effect=OSError('archive failure')),self.assertRaises(OSError):self.save(state,packed)
        self.assertEqual(before,packed.read_bytes())
    def test_bounds_readonly_rows_and_snapshot_output(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for mode in ('rename','string','extra'):
            state=self.open()
            if mode=='rename':state['tables']['fields'][0][0]='oops'
            elif mode=='string':state['tables']['fields'][1][1]='x'*1025
            else:state['tables']['fields'].append(['x','y'])
            with self.assertRaises(ValueError):self.save(state)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,self.path,self.root/'snapshot.zip',tool)
    def test_existing_ankh_mode_requires_one_original_pickup(self):
        state=self.open();state['tables']['fields'][4][1]='ankh'
        with self.assertRaisesRegex(ValueError,'exactly one ankh'):self.save(state)
        obj=tool.read_json(self.root/self.path);obj['gameplay']={'actors':[{'type':48,'x':640,'y':128}]};tool.write_atomic(self.root/self.path,tool.dump(obj))
        state=self.open();state['tables']['fields'][4][1]='ankh';self.save(state)
        self.assertEqual(tool.read_json(self.root/self.path)['gameplay']['exit'],'ankh')
        state=self.open();state['tables']['fields'][4][1]='custom'
        with self.assertRaisesRegex(ValueError,'mode'):self.save(state)
        state=self.open();state['tables']['fields'][4][1]='sector';self.save(state)
        self.assertEqual(tool.read_json(self.root/self.path)['gameplay']['actors'],obj['gameplay']['actors'])

    def test_multiple_exits_and_unsupported_map_fields_rejected(self):
        obj=tool.read_json(self.root/self.path);obj['exits']['other']='end';tool.write_atomic(self.root/self.path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'one linear'):self.open()
        obj['exits']={'leave':'campaign:map/second'};obj['netricsa']='campaign:netricsa/custom';tool.write_atomic(self.root/self.path,tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'NETRICSA'):self.open()


if __name__=='__main__':unittest.main()
