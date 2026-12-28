"""Private custom-arena geometry/scenery compiler coverage."""
import copy,struct,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,map_compiler,map_source
from map_fixtures import polygons,text
from sprite_fixtures import populate
from png_profile import encode

def fixture(root,convex=False):
    tool.init(root,'arena');tool.new_map(root,'first')
    _,obj,_=populate(root,tool)
    obj['collision']={'shape':'cylinder','radius':24,'height':64}
    tool.write_atomic(root/'definitions/object/prop.object.json',tool.dump(obj))
    source=polygons([[(0,0),(0,1024),(1024,1024),(1024,0)]])
    source['thing']=[dict(type=2,x=128+256*(i%4),y=128+256*(i//4),angle=i*22,height=0,user_ssa_id=f'start{i}') for i in range(16)]
    source['thing'].append(dict(type=100,x=512,y=512,angle=0,height=0,user_ssa_id='prop',user_ssa_definition=obj['id']))
    tool.write_atomic(root/'maps/first.udmf',map_source.encode_source(text(source)))
    if convex:
        path=root/'definitions/map/first.map.json';m=tool.read_json(path);m.update(spatialProfile='sector-tree',gameplay={'title':'Arena geometry'})
        tool.write_atomic(path,tool.dump(m))
        palette=tool.read_json(root/'definitions/palette/main.palette.json')['colors']
        for name,index in (('wall',5),('next',7)):
            tool.write_atomic(root/f'images/{name}.png',encode(64,64,bytes([index])*4096,palette))
    return source

class ArenaPreviewTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)/'source';self.source=fixture(self.root)
    def compile(self):
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        return map_compiler.compile_arena(self.root,'arena:map/first',tool)
    def test_determinism_starts_and_singleplayer_isolation(self):
        result=self.compile();self.assertEqual(result,self.compile())
        self.assertEqual(list(result),['map.wod','preview.json','scene.bin','starts.bin'])
        self.assertEqual(result['starts.bin'][:16],b'SSAAST01'+struct.pack('<HHI',16,16,0))
        self.assertEqual(struct.unpack_from('<hhHH',result['starts.bin'],16),(128,128,64,0))
        with self.assertRaises(ValueError):map_compiler.compile_map(self.root,'arena:map/first',tool)
    def test_reject_invalid_starts(self):
        original=copy.deepcopy(self.source)
        for name in ('empty','too-many','singleplayer','outside','boundary','overlap','diagonal','height','elevation','prop'):
            self.source=copy.deepcopy(original)
            if name=='empty':self.source['thing']=self.source['thing'][16:]
            elif name=='too-many':self.source['thing'].append(dict(original['thing'][0],user_ssa_id='extra'))
            elif name=='singleplayer':self.source['thing'][0]['type']=1
            elif name=='outside':self.source['thing'][1]['x']=-128
            elif name=='boundary':self.source['thing'][1]['x']=32
            elif name=='overlap':self.source['thing'][1].update(x=128,y=128)
            elif name=='diagonal':self.source['thing'][1].update(x=200,y=200)
            elif name=='height':self.source['thing'][1]['height']=1
            elif name=='elevation':self.source['thing'][1]['user_ssa_elevation']='absolute'
            elif name=='prop':self.source['thing'][1].update(x=512,y=512)
            with self.subTest(name=name),self.assertRaises(ValueError):self.compile()
    def test_reject_campaign_fields(self):
        path=self.root/'definitions/map/first.map.json';original=tool.read_json(path)
        for key,value in [('actors',[]),('loadout',{}),('movers',[]),('events',[]),('teleports',[]),('switches',[]),('encounters',{})]:
            m=copy.deepcopy(original);m['gameplay']={key:value};tool.write_atomic(path,tool.dump(m))
            with self.subTest(key=key),self.assertRaises(ValueError):self.compile()
    def test_reject_non_solid_surfaces(self):
        self.source['sector'][0]['user_ssa_surface']='solid';self.compile()
        self.source['sector'][0]['user_ssa_surface']='water'
        with self.assertRaises(ValueError):self.compile()
    def test_small_arena_and_ordinary_map_preserved(self):
        self.source['thing']=self.source['thing'][:1]+self.source['thing'][16:]
        arena=self.compile();self.assertEqual(struct.unpack_from('<HH',arena['starts.bin'],8),(1,1))
        self.source['thing'][0]['type']=1
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        normal=map_compiler.compile_map(self.root,'arena:map/first',tool)
        self.assertEqual(normal,{k:v for k,v in arena.items() if k!='starts.bin'})
    def test_sector_tree_static_materials(self):
        root=Path(self.temp.name)/'convex';fixture(root,True)
        compiled=map_compiler.compile_arena(root,'arena:map/first',tool)
        self.assertNotIn(b'SSATEXA1',compiled['scene.bin']);self.assertEqual(compiled['scene.bin'][:8],b'SSAMAP04')
    def test_export_does_not_write_inside_source(self):
        with self.assertRaises(ValueError):map_compiler.export_arena(self.root,'arena:map/first',self.root/'bad.zip',tool)
        self.assertFalse((self.root/'bad.zip').exists())

if __name__=='__main__':unittest.main()
