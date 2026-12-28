"""Original arena items: no new effects, encounter controllers or schedules."""
import copy,struct,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,map_source
from test_arena_preview import fixture
from map_fixtures import text

def item_fixture(root,convex=True,schedule=12):
    source=fixture(root,convex)
    if not convex:source['sector'][0].update(heightfloor=64,heightceiling=192)
    path=root/tool.add(root,'pickup','health');pickup=tool.read_json(path);pickup['baseType']=39
    tool.write_atomic(path,tool.dump(pickup))
    for i,(x,y) in enumerate(((128,192),(896,832))):
        source['thing'].append(dict(type=102,x=x,y=y,angle=0,height=0,user_ssa_id=f'health{i}',user_ssa_definition=pickup['id']))
    for i,(x,y) in enumerate(((256,256),(768,768))):
        source['thing'].append(dict(type=3,x=x,y=y,angle=90,height=0,user_ssa_id=f'pad{i}'))
    path=root/'definitions/map/first.map.json';m=tool.read_json(path)
    m['gameplay']={'title':'Arena original items','arenaRespawn':schedule};tool.write_atomic(path,tool.dump(m))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    return source

class ArenaItemTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)/'source';self.source=item_fixture(self.root)
    def compile(self):
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        return map_compiler.compile_arena(self.root,'arena:map/first',tool)
    def settings(self,gameplay):
        path=self.root/'definitions/map/first.map.json';m=tool.read_json(path);m['gameplay']=gameplay;tool.write_atomic(path,tool.dump(m))
    def test_all_original_schedules_and_encoding(self):
        for schedule in range(12,16):
            self.settings({'title':'Items','arenaRespawn':schedule})
            result=self.compile();self.assertEqual(result,self.compile())
            self.assertEqual(result['starts.bin'][:16],b'SSAAST02'+struct.pack('<4H',16,16,2,schedule))
            self.assertEqual(struct.unpack_from('<hhHH',result['starts.bin'],144),(256,256,0,0))
    def test_reject_missing_or_custom_schedule(self):
        for schedule in (None,True,0,11,16,'12',{},[],-1):
            self.settings({} if schedule is None else {'arenaRespawn':schedule})
            with self.subTest(schedule=schedule),self.assertRaises(ValueError):self.compile()
    def test_pickups_without_pads(self):
        self.source['thing']=[t for t in self.source['thing'] if t['type']!=3];self.settings({'title':'Placed items'})
        self.assertEqual(self.compile()['starts.bin'][:16],b'SSAAST02'+struct.pack('<4H',16,16,0,0))
        self.settings({'arenaRespawn':12})
        with self.assertRaises(ValueError):self.compile()
    def test_pads_without_placed_pickups(self):
        self.source['thing']=[t for t in self.source['thing'] if t['type']!=102]
        self.assertEqual(self.compile()['starts.bin'][:8],b'SSAAST02')
    def test_reject_invalid_pads(self):
        original=copy.deepcopy(self.source)
        for kind in ('outside','wall','prop','duplicate','height','absolute','capacity'):
            self.source=copy.deepcopy(original);pad=self.source['thing'][-1]
            if kind=='outside':pad['x']=-10
            elif kind=='wall':pad['x']=32
            elif kind=='prop':pad.update(x=512,y=512)
            elif kind=='duplicate':pad.update(x=256,y=256)
            elif kind=='height':pad['height']=1
            elif kind=='absolute':pad['user_ssa_elevation']='absolute'
            else:self.source['thing'] += [dict(pad,user_ssa_id=f'extra{i}') for i in range(63)]
            with self.subTest(kind=kind),self.assertRaises(ValueError):self.compile()
    def test_reject_ankh_custom_effect_and_encounter(self):
        path=self.root/'definitions/pickup/health.pickup.json';original=tool.read_json(path)
        for field,value in (('baseType',48),('amount',2),('inventoryEffect',{'health':999})):
            p=copy.deepcopy(original);p[field]=value;tool.write_atomic(path,tool.dump(p))
            with self.subTest(field=field),self.assertRaises(ValueError):self.compile()
        tool.write_atomic(path,tool.dump(original));self.source['thing'][17]['user_ssa_group']='ambush'
        with self.assertRaises(ValueError):self.compile()
    def test_singleplayer_rejects_arena_items(self):
        self.compile()
        with self.assertRaises(ValueError):map_compiler.compile_map(self.root,'arena:map/first',tool)

if __name__=='__main__':unittest.main()
