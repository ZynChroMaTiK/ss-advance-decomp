import copy,struct,tempfile,unittest,zipfile
from pathlib import Path
from test_coop_compiler import fixture as team_fixture
import ssa_tool as tool,map_source,map_compiler,encounter_editor
from sprite_editor import source_files
from map_fixtures import polygons,text

def fixture(root,players=2,convex=False,offset=0,boss=15):
    plan=team_fixture(root,players,convex,offset)
    definitions=[]
    for name,base in (('wave0',7),('wave1',9)):
        tool.add(root,'enemy',name);path=root/f'definitions/enemy/{name}.enemy.json';value=tool.read_json(path)
        value.update(baseType=base,health=0);path.write_bytes(tool.dump(value));definitions.append(value['id'])
    source=polygons([[(x,0),(x,1024),(x+1024,1024),(x+1024,0)] for x in (0,1024,2048,3072)],ceilings=[384]*4)
    source['sector'][3]['user_ssa_exit']='leave'
    for item in source['vertex']+source['thing']:item['x']+=offset;item['y']+=offset
    for phase in range(2):source['thing'].append(dict(type=101,x=offset+2560,y=offset+256+phase*512,angle=0,height=0,
        user_ssa_id=f'guard{phase}',user_ssa_definition=definitions[phase],user_ssa_group=f'wave{phase}'))
    for name in ('first','second'):
        path=root/f'definitions/map/{name}.map.json';value=tool.read_json(path)
        value['gameplay']=dict(title='Bounded original boss',actors=[dict(type=boss,x=offset+1536,y=offset+512)],
            encounters={'wave0':dict(delayTicks=3),'wave1':dict(afterKills=1,delayTicks=7)},bossPhases=['wave0','wave1'],
            loadout=dict(health=123,armor=0,weapons=list(range(1,11)),selected=3,ammo={'3':100,'4':100,'5':100,'6':25,'7':10,'8':3,'9':10,'10':10}))
        path.write_bytes(tool.dump(value));(root/f'maps/{name}.udmf').write_bytes(map_source.encode_source(text(source)))
    return plan

class BossPhasesTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name);self.root=self.work/'source';fixture(self.root)
        self.path='definitions/map/first.map.json'
    def compile(self):return map_compiler.compile_map(self.root,'campaign:map/first',tool,campaign=True)
    def test_compilation_and_editor_folder_archive(self):
        baseline=self.compile();scene=baseline['scene.bin'];at=scene.index(b'SSABOSS1')
        self.assertEqual(struct.unpack_from('<HHQQ',scene,at+8),(1,0,2,4))
        packed=self.work/'source.gro';tool.pack(self.root,packed)
        for source in (self.root,packed):
            before=source_files(source);model=self.work/'model.zip';request=self.work/'request.bin'
            encounter_editor.inspect(source,self.path,model,tool)
            with zipfile.ZipFile(model) as z:state=encounter_editor.unpack(z.read('state.bin'))
            self.assertEqual(state['tables']['boss'],[['wave0','wave1']]);request.write_bytes(encounter_editor.pack(state))
            encounter_editor.edit(source,request,tool);self.assertEqual(before,source_files(source))
            state['tables']['boss']=[['wave1','wave0']];request.write_bytes(encounter_editor.pack(state))
            encounter_editor.edit(source,request,tool,check=True);self.assertEqual(before,source_files(source))
            encounter_editor.edit(source,request,tool);after=source_files(source)
            self.assertEqual({n for n in before if before[n]!=after[n]},{self.path})
            self.assertEqual(tool.parse_json(after[self.path].decode())['gameplay']['bossPhases'],['wave1','wave0'])
    def test_invalid_bindings(self):
        original=tool.read_json(self.root/self.path)
        for phases in (None,[],['wave0'],['wave0','wave0'],['wave0','missing'],{'actor':1,'members':[2,4]},['wave0','wave1','wave0']):
            value=copy.deepcopy(original);value['gameplay']['bossPhases']=phases;(self.root/self.path).write_bytes(tool.dump(value))
            with self.subTest(phases=phases),self.assertRaises(ValueError):self.compile()
        for actors in ([],original['gameplay']['actors']*2):
            value=copy.deepcopy(original);value['gameplay']['actors']=actors;(self.root/self.path).write_bytes(tool.dump(value))
            with self.subTest(actors=actors),self.assertRaises(ValueError):self.compile()
        (self.root/self.path).write_bytes(tool.dump(original))
        path=self.root/'definitions/enemy/wave0.enemy.json';value=tool.read_json(path);value['baseType']=15;path.write_bytes(tool.dump(value))
        with self.assertRaisesRegex(ValueError,'non-boss'):self.compile()
    def test_empty_group_and_editor_rejection_preserve_source(self):
        geometry=map_source.parse(map_source.read_source((self.root/'maps/first.udmf').read_bytes()))
        geometry['thing']=[t for t in geometry['thing'] if t.get('user_ssa_group')!='wave1']
        (self.root/'maps/first.udmf').write_bytes(map_source.encode_source(text({k:geometry[k] for k in ('vertex','linedef','sidedef','sector','thing')})))
        with self.assertRaisesRegex(ValueError,'nonempty'):self.compile()
        model=self.work/'model.zip';encounter_editor.inspect(self.root,self.path,model,tool)
        with zipfile.ZipFile(model) as z:state=encounter_editor.unpack(z.read('state.bin'))
        for rows in ([],[['wave0','']],[['wave0','wave0']],[['wave0','missing']]):
            changed=copy.deepcopy(state);changed['tables']['boss']=rows;request=self.work/'request.bin';request.write_bytes(encounter_editor.pack(changed))
            before=source_files(self.root)
            with self.subTest(rows=rows),self.assertRaises(ValueError):encounter_editor.edit(self.root,request,tool)
            self.assertEqual(before,source_files(self.root))
    def test_unbound_existing_map_bytes(self):
        value=tool.read_json(self.root/self.path);value['gameplay'].pop('bossPhases');(self.root/self.path).write_bytes(tool.dump(value))
        scene=self.compile()['scene.bin'];self.assertNotIn(b'SSABOSS1',scene)

if __name__=='__main__':unittest.main()
