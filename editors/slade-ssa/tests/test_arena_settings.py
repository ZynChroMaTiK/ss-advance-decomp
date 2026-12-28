import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import arena_editor as editor,ssa_tool as tool,map_compiler,map_source,sprite_editor
from test_arena_items import item_fixture
from test_arena_editors import inspect,save
from map_fixtures import text

MAP='definitions/map/first.map.json'
ID='arena:map/first'

class ArenaSettingsTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.work=Path(self.tmp.name)
        self.root=self.work/'source';self.geometry=item_fixture(self.root);self.model=self.work/'model.zip';self.request=self.work/'request.bin'
    def open(self,source=None):return inspect(editor,source or self.root,MAP,self.model)
    def definition(self,change):
        path=self.root/MAP;obj=tool.read_json(path);change(obj);tool.write_atomic(path,tool.dump(obj))
    def test_folder_gro_schedule_only_and_identical_export(self):
        archive=self.work/'source.gro';tool.pack(self.root,archive);exports=[]
        for i,source in enumerate((self.root,archive)):
            before=sprite_editor.source_files(source);state=self.open(source)
            self.assertEqual(state['tables']['fields'],[['mapId',ID],['playerStarts','16'],['itemPads','2'],['itemSchedule','12']])
            self.assertEqual(editor.maps(source,tool),ID)
            state['tables']['fields'][3][1]='13';save(editor,source,state,self.request,True)
            self.assertEqual(before,sprite_editor.source_files(source))
            save(editor,source,state,self.request)
            after=sprite_editor.source_files(source);self.assertEqual({k for k in after if before[k]!=after[k]},{MAP})
            obj=tool.read_json(self.root/MAP) if i==0 else __import__('json').loads(after[MAP]);self.assertEqual(obj['gameplay'],{'title':'Arena original items','arenaRespawn':13})
            with self.assertRaises(ValueError):save(editor,source,state,self.request)
            path=self.work/f'arena{i}.zip';editor.export(source,ID,path,tool);exports.append(path.read_bytes())
        self.assertEqual(*exports)
    def test_invalid_values_and_readonly_fields_leave_source_intact(self):
        state=self.open();before=sprite_editor.source_files(self.root)
        for row,value in ((0,'other:map/first'),(1,'2'),(2,'0'),(3,'0'),(3,'99'),(3,'012'),(3,'-1')):
            candidate=copy.deepcopy(state);candidate['tables']['fields'][row][1]=value
            with self.subTest(row=row,value=value),self.assertRaises(ValueError):save(editor,self.root,candidate,self.request)
            self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_repairs_missing_schedule_and_noop_keeps_bytes(self):
        self.definition(lambda m:m['gameplay'].pop('arenaRespawn'));state=self.open()
        self.assertEqual(state['tables']['fields'][3][1],'0');state['tables']['fields'][3][1]='14';save(editor,self.root,state,self.request)
        state=self.open();before=sprite_editor.source_files(self.root);save(editor,self.root,state,self.request)
        self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_no_pad_schedule_clear_preserves_title(self):
        self.geometry['thing']=[t for t in self.geometry['thing'] if t['type']!=3]
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.geometry)))
        state=self.open();self.assertEqual(state['tables']['fields'][2][1],'0')
        with self.assertRaises(ValueError):save(editor,self.root,state,self.request)
        state['tables']['fields'][3][1]='0';save(editor,self.root,state,self.request)
        self.assertEqual(tool.read_json(self.root/MAP)['gameplay'],{'title':'Arena original items'})
    def test_existing_campaign_fields_are_rejected_not_removed(self):
        self.definition(lambda m:m['gameplay'].update(loadout={'health':100}))
        state=self.open();state['tables']['fields'][3][1]='15';before=sprite_editor.source_files(self.root)
        with self.assertRaises(ValueError):save(editor,self.root,state,self.request)
        self.assertEqual(before,sprite_editor.source_files(self.root))
    def test_native_source_geometry_revalidated(self):
        self.geometry['thing'][-1]['x']=0
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.geometry)))
        state=self.open();state['tables']['fields'][3][1]='15'
        with self.assertRaises(ValueError):save(editor,self.root,state,self.request)
    def test_request_bounds_and_trailing_bytes(self):
        data=editor.pack(self.open());self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (data[:-1],data+b'!',b'X'*65537,b'BADMAGIC'+data[8:],data[:40]+b'\xff'*4+data[44:]):
            with self.subTest(size=len(bad)),self.assertRaises(ValueError):editor.unpack(bad)
        state=self.open();state['tables']['fields'][3][1]='x'*1025
        with self.assertRaises(ValueError):editor.pack(state)
    def test_export_failure_preserves_existing_output_and_source(self):
        output=self.work/'output.zip';output.write_bytes(b'keep');before=sprite_editor.source_files(self.root)
        with self.assertRaises(ValueError):editor.export(self.root,'arena:map/missing',output,tool)
        self.assertEqual(output.read_bytes(),b'keep');self.assertEqual(before,sprite_editor.source_files(self.root))
        with self.assertRaises(ValueError):editor.export(self.root,ID,self.root/'output.zip',tool)
        original=map_compiler.compile_arena
        def mutate(*args):
            result=original(*args);self.definition(lambda m:m.update(title='changed'));return result
        with patch.object(map_compiler,'compile_arena',side_effect=mutate),self.assertRaises(ValueError):editor.export(self.root,ID,output,tool)
        self.assertEqual(output.read_bytes(),b'keep')
    def test_play_arguments_wait_lifetime_and_failures(self):
        import source_mod
        game=self.work/'game.exe';game.write_bytes(b'test');rom=self.work/'ROM.gba';cache=self.work/'cache';seen=[]
        def run(args,**kwargs):
            self.assertTrue(Path(kwargs['cwd']).is_dir());self.assertEqual(args[0:4],[str(game),str(rom),'--host','1'])
            self.assertIn('--arena-source',args);self.assertIn('--net-frames',args);self.assertNotEqual(args[args.index('--port')+1],'0')
            seen.append(Path(kwargs['cwd']));kwargs['stdout'].write(b'completed test');return type('Result',(),{'returncode':0})()
        with patch.object(source_mod,'prepare') as prepare,patch.object(editor.subprocess,'run',side_effect=run):
            self.assertIn('completed test',editor.play(self.root,ID,rom,game,tool,cache=cache,frames=360))
            self.assertEqual(prepare.call_args.kwargs['arena_id'],ID);self.assertEqual(prepare.call_args.kwargs['lease_pid'],__import__('os').getpid())
        self.assertFalse(seen[0].exists())
        with patch.object(source_mod,'prepare'),patch.object(editor.subprocess,'run',return_value=type('Result',(),{'returncode':2})()),self.assertRaises(ValueError):editor.play(self.root,ID,rom,game,tool,frames=1)
        for bad in (None,''):
            with self.assertRaises(ValueError):editor.play(self.root,bad,rom,game,tool)
        with self.assertRaises(ValueError):editor.play(self.root,ID,rom,game,tool,frames=0)

if __name__=='__main__':unittest.main()
