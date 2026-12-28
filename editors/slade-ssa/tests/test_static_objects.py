from pathlib import Path
import copy
import json
import io
import zipfile
import struct
import sys
import tempfile
import unittest
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'backend')]
import ssa_tool as tool
import map_compiler, map_source
from sprite_fixtures import populate
from map_fixtures import text


class StaticObjects(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'project'
        tool.init(self.root,'props');tool.new_map(self.root,'first')
        self.source,self.obj,self.sprite=populate(self.root,tool)
    def tearDown(self):self.temp.cleanup()
    def compile(self):return map_compiler.compile_map(self.root,'props:map/first',tool)
    def write(self,obj):tool.write_atomic(self.root/tool.manifest(self.root)['assets'][obj['id']],tool.dump(obj))
    def test_decorative_and_solid(self):
        original=self.compile();self.assertEqual(original,self.compile())
        self.assertEqual(original['scene.bin'][:8],b'SSAMAP02')
        self.assertEqual(json.loads(original['preview.json'])['version'],2)
        self.obj['collision']={'shape':'cylinder','radius':24,'height':64};self.write(self.obj)
        solid=self.compile();self.assertNotEqual(original['scene.bin'],solid['scene.bin'])
        self.assertEqual(original['map.wod'],solid['map.wod'])
        self.assertEqual(struct.unpack_from('<HH',solid['scene.bin'],-1024-6),(24,64))
    def test_reject_unsupported_semantics(self):
        for field,value in [('directions',4),('worldSize',[32,32]),('frames',self.sprite['frames']*2)]:
            bad=copy.deepcopy(self.sprite);bad[field]=value;self.write(bad)
            with self.subTest(field=field),self.assertRaises(ValueError):self.compile()
            self.write(self.sprite)
        for collision in ({'shape':'cylinder','radius':33,'height':64},{'shape':'cylinder','radius':12.5,'height':64},
                          {'shape':'box','width':32,'depth':32,'height':64},{'shape':'none','ignored':True}):
            bad=copy.deepcopy(self.obj);bad['collision']=collision;self.write(bad)
            with self.subTest(collision=collision),self.assertRaises(ValueError):self.compile()
        self.write(self.obj)
        bad=copy.deepcopy(self.obj);bad['health']=10;self.write(bad)
        with self.assertRaises(ValueError):self.compile()
    def test_placement_admission(self):
        self.obj['collision']={'shape':'cylinder','radius':24,'height':64};self.write(self.obj)
        for x,y,z in ((-100,128,0),(128,128,0),(320,8,0),(320,128,-1),(320,128,150)):
            src=copy.deepcopy(self.source);src['thing'][1].update(x=x,y=y,height=z)
            tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(src)))
            with self.subTest(position=(x,y,z)),self.assertRaises(ValueError):self.compile()

    def test_convex_scenery_budget_and_bounds(self):
        obj=tool.read_json(self.root/'definitions/map/first.map.json')
        obj.update(spatialProfile='sector-tree',gameplay={'title':'Scenery'})
        self.write(obj)
        self.obj['collision']={'shape':'cylinder','radius':24,'height':64};self.write(self.obj)
        src=copy.deepcopy(self.source)
        src['thing']=[src['thing'][0]]+[dict(src['thing'][1],x=320,y=8,user_ssa_id=f'prop-{i}') for i in range(64)]
        def save():tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(src)))
        save();self.assertEqual(self.compile()['scene.bin'][:8],b'SSAMAP04')
        src['thing'].append(dict(src['thing'][-1],user_ssa_id='prop-64'));save()
        with self.assertRaises(ValueError):self.compile()
        src['thing'].pop();src['thing'][1]['x']=-1;save()
        with self.assertRaises(ValueError):self.compile()

    def test_wide_scenery_budget_and_radius(self):
        obj=tool.read_json(self.root/'definitions/map/first.map.json')
        obj.update(spatialProfile='sector-tree',gameplay={'title':'Wide scenery'})
        self.write(obj)
        self.obj['collision']={'shape':'cylinder','radius':128,'height':64};self.write(self.obj)
        src=copy.deepcopy(self.source)
        for v in src['vertex']:v['x']+=10000
        for t in src['thing']:t['x']+=10000
        src['thing']=[src['thing'][0]]+[dict(src['thing'][1],user_ssa_id=f'prop-{i}') for i in range(256)]
        def save():tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(src)))
        save();scene=self.compile()['scene.bin'];self.assertTrue(struct.unpack_from('<H',scene,50)[0]&256)
        src['thing'].append(dict(src['thing'][-1],user_ssa_id='overflow'));save()
        with self.assertRaises(ValueError):self.compile()
        src['thing'].pop();save();self.obj['collision']['radius']=129;self.write(self.obj)
        with self.assertRaises(ValueError):self.compile()

    def test_linked_sprite_override_and_capability(self):
        from link_fixtures import linked
        from map_fixtures import corridor
        from png_profile import encode
        from catalog import definition
        import package_resolver, runtime_mod
        work=Path(self.temp.name)/'linked';work.mkdir();profile=linked(work)
        base=work/'campaign';source,_,_=populate(base,tool)
        src=corridor();src['sector'][2]['user_ssa_exit']='leave';src['thing'].append(source['thing'][1])
        tool.write_atomic(base/'maps/first.udmf',map_source.encode_source(text(src)))
        patch=work/'patch';m=tool.read_json(patch/'mod.json')
        sprite=definition('sprite','patch','replacement');sprite.update(image='images/prop.png',worldSize=[64,64])
        path='definitions/sprite/replacement.sprite.json'
        tool.write_atomic(patch/path,tool.dump(sprite));m['assets'][sprite['id']]=path
        m['overrides']['campaign:sprite/prop']=sprite['id'];tool.write_atomic(patch/'mod.json',tool.dump(m))
        palette=tool.read_json(patch/'definitions/palette/main.palette.json')['colors']
        tool.write_atomic(patch/'images/prop.png',encode(32,32,bytes([25])*1024,palette,True))
        entries,lock,_=package_resolver.build(profile,tool)
        with zipfile.ZipFile(io.BytesIO(entries['maps/000.zip'])) as archive:
            self.assertEqual(archive.read('scene.bin')[-1024:],bytes([25])*1024)
        self.assertEqual(lock['overrides']['campaign:sprite/prop'],sprite['id'])
        packed=runtime_mod.package(entries,'campaign','campaign','0.1.0','Sprites',tool)
        self.assertIn('static-sprites-v1',json.loads(packed['mod.json'])['requiredCapabilities'])


if __name__=='__main__':unittest.main()
