import copy,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import control_editor as editor,ssa_tool as tool,map_compiler,map_source
from sprite_editor import source_files
from map_fixtures import polygons,text


def fixture(root):
    tool.init(root,'controls');tool.new_map(root,'first')
    source=polygons([[(x,0),(x,256),(x+256,256),(x+256,0)] for x in (0,256,512)],ceilings=[384]*3)
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    path=root/'definitions/family/main.family.json';obj=tool.read_json(path);obj['aliases']['SWON']=obj['aliases']['SSAWALL'];tool.write_atomic(path,tool.dump(obj))
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']=dict(title='Control test',
        movers=[dict(sector=1,kind='door',upper=224)],switches=[dict(id='relay',line=1,onTexture='SWON',movers=[0])],
        teleports=[dict(sector=2,x=128,y=128,angle=0)])
    tool.write_atomic(path,tool.dump(obj));return source


class ControlEditorTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';self.geometry=fixture(self.root)
        self.path='definitions/map/first.map.json';self.model=self.work/'model.zip';self.request=self.work/'state.bin'
    def open(self,source=None):
        editor.inspect(source or self.root,self.path,self.model,tool)
        with zipfile.ZipFile(self.model) as archive:return editor.unpack(archive.read('state.bin'))
    def save(self,state,source=None,check=False):
        self.request.write_bytes(editor.pack(state));return editor.edit(source or self.root,self.request,tool,check)
    def changed(self,source=None):
        state=self.open(source);state['tables']['movers'][0]=['0','id:sector1','door','','224','4','90','256']
        state['tables']['switches'][0][1]='id:line2';state['tables']['teleports'][0]=['id:sector2','160','128','180'];return state
    def write(self,obj):tool.write_atomic(self.root/self.path,tool.dump(obj))

    def test_folder_gro_roundtrip_and_only_selected_controls_changed(self):
        baseline=map_compiler.compile_map(self.root,'controls:map/first',tool);packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);state=self.changed(source);self.save(state,source,check=True);self.assertEqual(before,source_files(source));self.save(state,source)
            after=source_files(source);self.assertEqual(set(before),set(after));self.assertEqual({n for n in before if before[n]!=after[n]},{self.path});self.assertEqual(self.open(source)['tables'],state['tables'])
            old=tool.parse_json(before[self.path].decode());new=tool.parse_json(after[self.path].decode());self.assertEqual({k for k in old if old[k]!=new[k]},{'gameplay'});self.assertEqual(old['gameplay']['title'],new['gameplay']['title'])
            if source.is_file():stage=self.work/'restored';tool.unpack(source,stage)
            else:stage=source
            self.assertEqual(baseline['map.wod'],map_compiler.compile_map(stage,'controls:map/first',tool)['map.wod'])

    def test_noop_sparse_defaults_and_stable_alias_equivalence(self):
        before=source_files(self.root);compiled=map_compiler.compile_map(self.root,'controls:map/first',tool);self.save(self.open());self.assertEqual(before,source_files(self.root))
        state=self.open();state['tables']['movers'][0][1]='id:sector1';state['tables']['switches'][0][1]='id:line2';state['tables']['teleports'][0][0]='id:sector2';self.save(state)
        self.assertEqual(compiled,map_compiler.compile_map(self.root,'controls:map/first',tool))
        source=copy.deepcopy(self.geometry);source['sector'][1].update(user_ssa_id='merged',user_ssa_aliases='7:sector1');tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(source)))
        self.save(self.open());self.assertEqual(compiled,map_compiler.compile_map(self.root,'controls:map/first',tool))

    def test_mover_fields_limits_and_duplicate_sector(self):
        for col,values in [(1,['id:missing','index:3','1']),(2,['rotate','crusher']),(3,['1']),(4,['223','385']),(5,['0','5','1.5']),(6,['29','1801']),(7,['127','2049'])]:
            for value in values:
                state=self.open();state['tables']['movers'][0][col]=value;before=source_files(self.root)
                with self.subTest(col=col,value=value),self.assertRaises(ValueError):self.save(state)
                self.assertEqual(before,source_files(self.root))
        state=self.open();state['tables']['movers'].append(['1',*state['tables']['movers'][0][1:]])
        with self.assertRaisesRegex(ValueError,'duplicate mover'):self.save(state)
        state=self.open();state['tables']['movers'][0][2]='lift';state['tables']['movers'][0][4]='128';self.save(state)

    def test_mover_removal_is_tail_only_and_referenced_removal_rejected(self):
        state=self.open();state['tables']['movers']=[]
        with self.assertRaises(ValueError):self.save(state)
        state=self.open();state['tables']['movers'][0][0]='1'
        with self.assertRaisesRegex(ValueError,'reordered'):self.save(state)
        state=self.open();state['tables']['switches']=[];state['tables']['movers']=[];self.save(state)
        obj=tool.read_json(self.root/self.path);self.assertNotIn('movers',obj['gameplay']);self.assertNotIn('switches',obj['gameplay']);self.assertIn('teleports',obj['gameplay'])

    def test_switch_constraints_and_named_dependencies_preserved(self):
        for col,value in [(0,''),(1,'index:2'),(1,'id:missing'),(2,'MISSING'),(2,'SSAWALL'),(3,'1'),(3,'0,0'),(3,'0,'),(3,'-1')]:
            state=self.open();state['tables']['switches'][0][col]=value
            with self.subTest(col=col,value=value),self.assertRaises(ValueError):self.save(state)
        obj=tool.read_json(self.root/self.path);obj['gameplay']['events']=[dict(id='existing',afterSwitches=['relay'],movers=[0])];self.write(obj);before=source_files(self.root)
        state=self.open();state['tables']['switches'][0][0]='renamed'
        with self.assertRaisesRegex(ValueError,'dependencies'):self.save(state)
        self.assertEqual(before,source_files(self.root));self.save(self.changed());self.assertEqual(tool.read_json(self.root/self.path)['gameplay']['events'],obj['gameplay']['events'])

    def test_teleport_destination_and_duplicate_source(self):
        for col,values in [(0,['id:missing']),(1,['0','384','640']),(2,['0','256']),(3,['-1','360'])]:
            for value in values:
                state=self.open();state['tables']['teleports'][0][col]=value
                with self.subTest(col=col,value=value),self.assertRaises(ValueError):self.save(state)
        state=self.open();state['tables']['teleports'].append(state['tables']['teleports'][0][:])
        with self.assertRaisesRegex(ValueError,'duplicate teleport'):self.save(state)

    def test_unknown_fields_and_linked_override_rejected_without_changes(self):
        obj=tool.read_json(self.root/self.path);original=copy.deepcopy(obj);obj['gameplay']['movers'][0]['script']='custom';self.write(obj)
        with self.assertRaisesRegex(ValueError,'unsupported movers'):self.open()
        self.write(original);manifest=tool.manifest(self.root);manifest['dependencies']=[{'id':'basepack','release':'0.1.0'}];manifest['requiredCapabilities']=['indexed-world-v1'];manifest['overrides']={'basepack:material/wall':'controls:material/wall'};tool.write_atomic(self.root/'mod.json',tool.dump(manifest));before=source_files(self.root)
        with self.assertRaisesRegex(ValueError,'resolved local project'):self.save(self.changed())
        self.assertEqual(before,source_files(self.root))

    def test_stale_recheck_and_publication_failure(self):
        state=self.changed();(self.root/'notes.txt').write_text('edit')
        with self.assertRaisesRegex(ValueError,'changed since'):self.save(state)
        state=self.changed();before=source_files(self.root)
        with patch.object(editor,'source_files',side_effect=[before,dict(before,extra=b'changed')]),self.assertRaisesRegex(ValueError,'during'):self.save(state)
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            state=self.changed(source);before=source_files(source)
            with patch.object(tool,'write_atomic' if source.is_dir() else 'write_source_zip',side_effect=OSError('injected failure')),self.assertRaises(OSError):self.save(state,source)
            self.assertEqual(before,source_files(source))

    def test_ipc_bounds_truncation_and_output_protection(self):
        state=self.open();data=editor.pack(state);self.assertEqual(editor.pack(editor.unpack(data)),data)
        for bad in (b'',data[:-1],data+b'x',b'x'*65537):
            with self.assertRaises(ValueError):editor.unpack(bad)
        for key,count in [('movers',26),('switches',17),('teleports',17)]:
            bad=copy.deepcopy(state);bad['tables'][key]*=count
            with self.assertRaises(ValueError):editor.pack(bad)
        state['tables']['switches'][0][0]='x'*1025
        with self.assertRaises(ValueError):editor.pack(state)
        with self.assertRaisesRegex(ValueError,'outside'):editor.inspect(self.root,self.path,self.root/'snapshot.zip',tool)


if __name__=='__main__':unittest.main()
