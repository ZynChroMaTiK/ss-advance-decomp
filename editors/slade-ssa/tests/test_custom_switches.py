import copy,json,struct,tempfile,unittest
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,map_source,runtime_mod
from fence_fixtures import populate
from map_fixtures import text

class CustomSwitches(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'source'
        tool.init(self.root,'fences');tool.new_map(self.root,'first');self.source,_=populate(self.root,tool)
        p=self.root/'definitions/family/main.family.json';family=tool.read_json(p)
        family['aliases']['SWON']=family['aliases']['SSAWALL'];tool.write_atomic(p,tool.dump(family))
        self.path=self.root/'definitions/map/first.map.json';self.obj=tool.read_json(self.path)
        self.obj['gameplay']={'switches':[{'id':'relay','line':'line1','onTexture':'SWON','movers':[]}],
            'actors':[{'type':6,'x':600,'y':128,'afterSwitch':'relay','delayTicks':35}]}
    def tearDown(self):self.temp.cleanup()
    def compile(self,obj=None):
        tool.write_atomic(self.path,tool.dump(obj or self.obj))
        return map_compiler.compile_map(self.root,'fences:map/first',tool)
    def test_event_switch_roundtrip_and_capability(self):
        result=self.compile();scene=result['scene.bin'];at=scene.index(b'SSASWCH1')
        self.assertEqual(scene[50]&16,16);self.assertEqual(struct.unpack_from('<HH',scene,at+8),(1,0))
        self.assertEqual(struct.unpack_from('<H',scene,at+20)[0],1)
        package=runtime_mod.package({'maps/000.zip':tool.zip_bytes(result)},'campaign','fences','0.1.0','Switch',tool)
        self.assertIn('use-switches-v1',json.loads(package['mod.json'])['requiredCapabilities'])
        self.assertEqual(result,self.compile())
    def test_switch_rejects_bad_targets_and_conditions(self):
        changes=[('line','missing'),('line',2),('onTexture','MISSING'),('onTexture','FENCE'),('onTexture','SSAWALL'),('movers',[8]),('movers',[0,0]),('id','')]
        for key,value in changes:
            obj=copy.deepcopy(self.obj);obj['gameplay']['switches'][0][key]=value
            with self.subTest(key=key,value=value),self.assertRaises(ValueError):self.compile(obj)
        for value in ('missing',42,False):
            obj=copy.deepcopy(self.obj);obj['gameplay']['actors'][0]['afterSwitch']=value
            with self.subTest(condition=value),self.assertRaises(ValueError):self.compile(obj)
    def test_merged_line_alias_keeps_compiled_switch_identical(self):
        expected=self.compile()
        line=next(l for l in self.source['linedef'] if l['user_ssa_id']=='line1')
        line['user_ssa_id']='surviving-line';line['user_ssa_aliases']='5:line1'
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        self.assertEqual(expected,self.compile())
    def test_switch_without_action_and_duplicate_line_rejected(self):
        obj=copy.deepcopy(self.obj);obj['gameplay']['actors']=[]
        with self.assertRaises(ValueError):self.compile(obj)
        obj=copy.deepcopy(self.obj);obj['gameplay']['switches'].append(dict(obj['gameplay']['switches'][0],id='duplicate'))
        obj['gameplay']['actors'].append(dict(obj['gameplay']['actors'][0],x=650,afterSwitch='duplicate'))
        with self.assertRaises(ValueError):self.compile(obj)
    def test_switch_opens_door_and_starts_platform(self):
        self.source['sector'][1]['heightceiling']=384
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        for kind in ('door','lift'):
            obj=copy.deepcopy(self.obj);obj['gameplay']['movers']=[{'kind':kind,'sector':1,'upper':224 if kind=='door' else 128}]
            obj['gameplay']['switches'][0]['movers']=[0]
            result=self.compile(obj);at=result['scene.bin'].index(b'SSASWCH1')
            self.assertEqual(struct.unpack_from('<H',result['scene.bin'],at+18)[0],1)

if __name__=='__main__':unittest.main()
