import copy
import struct
from test_map_compiler import MapCompilerTests
from map_fixtures import polygons, corridor
import ssa_tool as tool


class SectorTreeProfileTests(MapCompilerTests):
    def profile(self, **gameplay):
        path=self.root/'definitions/map/first.map.json'
        obj=tool.read_json(path);obj['spatialProfile']='sector-tree'
        obj['gameplay']={'title':'Cells',**gameplay};tool.write_atomic(path,tool.dump(obj))

    def test_tree_nodes_and_exact_flags(self):
        self.profile();entries=self.compile(corridor());wod=entries['map.wod']
        self.assertEqual(struct.unpack_from('<H',wod,12)[0],2)
        self.assertEqual(struct.unpack_from('<H',wod,14)[0],3)
        self.assertEqual(struct.unpack_from('<H',entries['scene.bin'],50)[0]&0x2060,0x2020)

    def test_disconnected_transport_and_rejections(self):
        source=polygons([[(0,0),(0,256),(256,256),(256,0)],[(512,0),(512,256),(768,256),(768,0)]])
        teleport=dict(sector=0,x=640,y=128,angle=90)
        self.profile(teleports=[teleport]);entries=self.compile(source)
        self.assertTrue(entries['scene.bin'][50]&128)
        at=entries['scene.bin'].index(b'SSATELE1')
        self.assertEqual(struct.unpack_from('<HhhH',entries['scene.bin'],at+12),(0,640,128,0))
        for change in ({'sector':2},{'x':512},{'x':128},{'angle':360},{'x':9000}):
            bad=copy.copy(teleport);bad.update(change);self.profile(teleports=[bad])
            with self.subTest(change=change),self.assertRaises(ValueError):self.compile(source)
        self.profile(teleports=[teleport,teleport])
        with self.assertRaises(ValueError):self.compile(source)

    def test_bsp_compatibility_and_bounds(self):
        # Enlarged bounds apply only to an explicit cell profile.
        source=polygons([[(0,0),(0,256),(256,256),(256,0)],[(6000,0),(6000,256),(6256,256),(6256,0)]])
        with self.assertRaises(ValueError):self.compile(source)
        self.profile();self.compile(source)
        source['vertex'][0]['x']=-9000
        self.assertTrue(struct.unpack_from('<H',self.compile(source)['scene.bin'],50)[0]&256)
        source['vertex'][0]['x']=-32001
        with self.assertRaises(ValueError):self.compile(source)


if __name__=='__main__':
    import unittest
    unittest.main()
