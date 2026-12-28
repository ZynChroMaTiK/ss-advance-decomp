import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import encounter_editor as editor,ssa_tool as tool,map_compiler,map_source
from sprite_editor import source_files
from test_actor_editor import fixture as actors
from map_fixtures import text
from test_sounds import wav


def fixture(root):
    geometry=actors(root);geometry['thing'][2]['user_ssa_group']='wave'
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(geometry)))
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
    obj['gameplay'].update(events=[dict(id='entry',bounds=[96,96,160,160],delayTicks=2),dict(id='release',afterEvents=['entry'],delayTicks=4)],
        encounters={'wave':dict(activateSector=0,afterEvent='release',delayTicks=10)},
        actors=[dict(type=6,x=560,y=80,angle=90,afterEvent='release',delayTicks=8)])
    tool.write_atomic(path,tool.dump(obj));return geometry


class EncounterEditorTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';self.geometry=fixture(self.root)
        self.path='definitions/map/first.map.json';self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def changed(self,source=None):
        state=self.open(source);state['tables']['events'][0][9]='5';state['tables']['events'][1][9]='7'
        state['tables']['groups'][0][1]='id:sector0';state['tables']['groups'][0][3]='20';state['tables']['actors'][0][6]='30';return state
    def write(self,obj):tool.write_atomic(self.root/self.path,tool.dump(obj))

    def test_folder_gro_roundtrip_selected_json_only(self):
        original=map_compiler.compile_map(self.root,'props:map/first',tool);packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,check=True);self.assertEqual(before,source_files(source));self.save(state,source);after=source_files(source)
            self.assertEqual(set(before),set(after));self.assertEqual({n for n in before if before[n]!=after[n]},{self.path});self.assertEqual(self.open(source)['tables'],state['tables'])
            old=tool.parse_json(before[self.path].decode());new=tool.parse_json(after[self.path].decode());self.assertEqual({k for k in old if old[k]!=new[k]},{'gameplay'})
            for key in ('type','x','y','angle'):self.assertEqual(old['gameplay']['actors'][0][key],new['gameplay']['actors'][0][key])
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            else:stage=source
            self.assertEqual(original['map.wod'],map_compiler.compile_map(stage,'props:map/first',tool)['map.wod'])

    def test_sparse_noop_stable_ids_and_sentinel(self):
        before=source_files(self.root);self.save(self.open());self.assertEqual(before,source_files(self.root))
        original=map_compiler.compile_map(self.root,'props:map/first',tool);state=self.open();state['tables']['groups'][0][1]='id:sector0';self.save(state)
        self.assertEqual(original,map_compiler.compile_map(self.root,'props:map/first',tool))
        state=self.open();state['tables']['groups'][0][1]='index:65535';self.save(state);state=self.open();state['tables']['groups'][0][1]='';self.save(state)
        self.assertNotIn('activateSector',tool.read_json(self.root/self.path)['gameplay']['encounters']['wave'])

    def test_regions_cycles_unknown_duplicate_dependencies_and_ids(self):
        cases=[(0,2,''),(0,4,'96'),(0,2,'-8193'),(0,9,'36001'),(0,9,'-1'),(0,7,'["release"]'),(1,7,'["missing"]'),
               (1,7,'["entry","entry"]'),(1,7,'entry'),(1,7,'{}'),(1,7,'[1]'),(0,6,'["missing"]'),(0,10,'[0]'),(1,1,'entry'),(0,1,'')]
        for row,col,value in cases:
            state=self.open();state['tables']['events'][row][col]=value;before=source_files(self.root)
            with self.subTest(row=row,col=col,value=value),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(before,source_files(self.root))

    def test_group_actor_conditions_and_unused_groups_are_validated(self):
        for table,col,values in [('groups',1,['index:65534','id:missing','0']),('groups',2,['-1','65']),('groups',3,['36001']),('groups',4,['missing']),('groups',5,['missing']),('actors',5,['65']),('actors',8,['missing'])]:
            for value in values:
                state=self.open();state['tables'][table][0][col]=value
                with self.subTest(table=table,col=col,value=value),self.assertRaises(ValueError):self.save(state)
        state=self.open();state['tables']['groups'].append(['unused','','','','','missing'])
        with self.assertRaisesRegex(ValueError,'unresolved'):self.save(state)
        state=self.open();state['tables']['groups'][0][2]='1';self.save(state,check=True)

    def test_readonly_actor_placement_and_fixed_event_order(self):
        for table,col,value in [('actors',0,'1'),('actors',1,'5'),('actors',2,'500'),('placements',2,'other'),('events',0,'1')]:
            state=self.open();state['tables'][table][0][col]=value
            with self.subTest(table=table,col=col),self.assertRaises(ValueError):self.save(state)
        state=self.open();state['tables']['actors']=[]
        with self.assertRaisesRegex(ValueError,'read-only'):self.save(state)

    def test_referenced_removal_and_group_rename_rejected(self):
        for table in ('events','groups'):
            state=self.open();state['tables'][table].pop()
            with self.subTest(table=table),self.assertRaises(ValueError):self.save(state)
        state=self.open();state['tables']['groups'][0][0]='renamed'
        with self.assertRaisesRegex(ValueError,'unresolved encounter group'):self.save(state)
        state=self.open();state['tables']['events'].append(['2','unused','','','','','','','','','']);self.save(state)
        state=self.open();state['tables']['events'].pop();self.save(state)

    def test_audio_event_and_emitter_references_block_rename(self):
        tool.add(self.root,'sound','cue');path=self.root/'definitions/sound/cue.sound.json';sound=tool.read_json(path);sound.update(sample='sounds/cue.wav');tool.write_atomic(self.root/sound['sample'],wav());tool.write_atomic(path,tool.dump(sound))
        tool.add(self.root,'emitter','cue');path=self.root/'definitions/emitter/cue.emitter.json';emitter=tool.read_json(path);emitter.update(sound=sound['id'],loop=False,activation='event');tool.write_atomic(path,tool.dump(emitter))
        original=tool.read_json(self.root/self.path);original['gameplay']['events'].append(dict(id='cue'))
        for binding in ('musicEvents','soundEvents','ambientEmitters'):
            obj=copy.deepcopy(original)
            if binding=='musicEvents':obj[binding]={'cue':''}
            elif binding=='soundEvents':obj[binding]={'cue':sound['id']}
            else:obj[binding]=[dict(emitter=emitter['id'],x=160,y=128,z=64,afterEvent='cue',stopEvent='release')]
            self.write(obj);self.save(self.open(),check=True);state=self.open();state['tables']['events'][2][1]='renamed';before=source_files(self.root)
            with self.subTest(binding=binding),self.assertRaises(ValueError):self.save(state)
            self.assertEqual(before,source_files(self.root))

    def test_unsupported_fields_and_linked_overrides(self):
        original=tool.read_json(self.root/self.path)
        for field,key in [('events','script'),('encounters','behavior')]:
            obj=copy.deepcopy(original);row=obj['gameplay'][field][0] if field=='events' else obj['gameplay'][field]['wave'];row[key]='new';self.write(obj)
            with self.assertRaisesRegex(ValueError,'unsupported'):self.open()
        self.write(original);manifest=tool.manifest(self.root);manifest.update(dependencies=[{'id':'basepack','release':'0.1.0'}],requiredCapabilities=['indexed-world-v1'],overrides={'basepack:material/wall':'props:material/wall'});tool.write_atomic(self.root/'mod.json',tool.dump(manifest))
        with self.assertRaisesRegex(ValueError,'resolved local project'):self.save(self.changed())

    def test_stale_recheck_and_atomic_failure(self):
        state=self.changed();(self.root/'notes.txt').write_text('edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected failure')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))

    def test_bounded_ipc_json_lists_and_output(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*(editor.MAX_STATE+1)):
            with self.assertRaises(ValueError):editor.unpack(bad)
        state['tables']['events']*=33
        with self.assertRaises(ValueError):editor.pack(state)
        state=self.open();state['tables']['events'][0][7]='x'*32769
        with self.assertRaises(ValueError):editor.pack(state)
        self.assertEqual(editor.parse_list('["comma,name","quote\\\"name"]'),['comma,name','quote"name'])
        for value in ('[true]','[25]','[0,0]','[{}]'):
            with self.assertRaises(ValueError):editor.parse_list(value,True)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,self.path,self.root/'snapshot.zip',tool)


if __name__=='__main__':unittest.main()
