import copy,json,struct,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,map_source,runtime_mod
from map_fixtures import corridor,text

class ArchitectureTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'mod'
        tool.init(self.root,'architecture');tool.new_map(self.root,'first')
        self.source=corridor();self.path=self.root/'definitions/map/first.map.json'
        self.obj=tool.read_json(self.path);self.obj['gameplay']={'loadout':{'weapons':[1]}}
    def tearDown(self):self.temp.cleanup()
    def compile(self):
        tool.write_atomic(self.path,tool.dump(self.obj))
        (self.root/'maps/first.udmf').write_bytes(map_source.encode_source(text(self.source)))
        return map_compiler.compile_map(self.root,'architecture:map/first',tool,campaign=True)
    def test_surfaces_and_exact_capability(self):
        self.source['sector'][1].update(user_ssa_surface='water',texturefloor='SSA009')
        self.source['sector'][2].update(user_ssa_surface='lava',texturefloor='SSA010')
        result=self.compile();scene=result['scene.bin']
        self.assertEqual(scene[50]&32,32)
        self.assertEqual(scene[-15:],b'SSAARCH1'+struct.pack('<HH',3,0)+bytes([0,1,2]))
        package=runtime_mod.package({'maps/000.zip':tool.zip_bytes(result)},'campaign','architecture','1.0.0','Test',tool)
        self.assertIn('architecture-v1',json.loads(package['mod.json'])['requiredCapabilities'])
        self.assertEqual(result,self.compile())
    def test_reject_ambiguous_water_and_bad_surface(self):
        saved=copy.deepcopy(self.source)
        for surface in ('water','unknown',3):
            self.source=copy.deepcopy(saved);self.source['sector'][1]['user_ssa_surface']=surface
            self.source['sector'][1]['texturefloor']=self.source['sector'][0]['texturefloor']
            with self.subTest(surface=surface),self.assertRaises(ValueError):self.compile()
    def test_start_and_movers_must_be_dry(self):
        self.source['sector'][0].update(user_ssa_surface='lava',texturefloor='SSA010')
        with self.assertRaises(ValueError):self.compile()
        self.source=corridor();self.source['sector'][1].update(user_ssa_surface='lava',texturefloor='SSA010')
        self.obj['gameplay']['movers']=[{'sector':1,'kind':'lift','lower':0,'upper':16}]
        with self.assertRaises(ValueError):self.compile()
    def test_legacy_scene_has_no_extension(self):
        result=self.compile();self.assertFalse(result['scene.bin'][50]&32)
        self.assertNotIn(b'SSAARCH1',result['scene.bin'])
    def test_stable_mover_ids_and_merge_aliases_keep_surface_checks(self):
        self.obj['spatialProfile']='sector-tree'
        floor=self.source['sector'][1].get('heightfloor',0)
        for sector in self.source['sector']:sector['heightceiling']=floor+256
        self.obj['gameplay']['movers']=[{'sector':1,'kind':'lift','lower':floor,'upper':floor+16}]
        expected=self.compile()
        self.obj['gameplay']['movers'][0]['sector']=self.source['sector'][1]['user_ssa_id']
        self.assertEqual(expected,self.compile())
        old=self.source['sector'][1]['user_ssa_id'];self.source['sector'][1]['user_ssa_id']='surviving-sector'
        self.source['sector'][1]['user_ssa_aliases']=str(len(old))+':'+old
        self.assertEqual(expected,self.compile())
        self.source['sector'][1].update(user_ssa_surface='lava',texturefloor='SSA010')
        with self.assertRaisesRegex(ValueError,'solid ground'):self.compile()
    def test_extended_span_requires_architecture(self):
        for v in self.source['vertex']:v['x']*=8
        result=self.compile()
        self.assertTrue(result['scene.bin'][50]&32)
        self.obj.pop('gameplay')
        with self.assertRaises(ValueError):self.compile()
    def test_extended_span_remains_bounded(self):
        for v in self.source['vertex']:v['x']=v['x']*12-1024
        with self.assertRaisesRegex(ValueError,'span exceeds profile bounds'):self.compile()

if __name__=='__main__':unittest.main()
