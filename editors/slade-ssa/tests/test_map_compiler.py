import hashlib
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import map_source
import map_compiler
from map_fixtures import polygons, corridor, text


class MapCompilerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(); self.root=Path(self.temp.name)/'project'
        tool.init(self.root,'maps'); tool.new_map(self.root,'first')
    def tearDown(self): self.temp.cleanup()
    def compile(self,source):
        (self.root/'maps/first.udmf').write_bytes(map_source.encode_source(text(source)))
        return map_compiler.compile_map(self.root,'maps:map/first',tool)

    def test_portals_heights_and_determinism(self):
        source=corridor(); result=self.compile(source)
        self.assertEqual(result,self.compile(source)); wod=result['map.wod']
        self.assertEqual(struct.unpack_from('<H',wod,10)[0],3)
        self.assertEqual(struct.unpack_from('<H',wod,12)[0],2)
        self.assertEqual(struct.unpack_from('<H',wod,14)[0],3)
        self.assertEqual(result['scene.bin'][8:40],hashlib.sha256(wod).digest())
        lines=struct.unpack_from('<I',wod,56)[0]
        self.assertEqual(sum(struct.unpack_from('<H',wod,lines+40*i+26)[0]==4 for i in range(10)),2)
        self.assertEqual(result['preview.json'],map_compiler.PROFILE)

    def test_invalid_topology(self):
        for mutation in ('concave','disconnected','overlap','open','duplicate','unused','t-junction','blocked-portal'):
            source=corridor()
            if mutation=='concave': source=polygons([[(0,0),(0,256),(128,256),(128,128),(256,128),(256,0)]])
            elif mutation=='disconnected': source=polygons([[(0,0),(0,256),(256,256),(256,0)],[(512,0),(512,256),(768,256),(768,0)]])
            elif mutation=='overlap': source=polygons([[(0,0),(0,256),(256,256),(256,0)],[(128,64),(128,320),(384,320),(384,64)]])
            elif mutation=='open': source['linedef'].pop()
            elif mutation=='duplicate': source['linedef'].append(dict(source['linedef'][0],user_ssa_id='duplicate'))
            elif mutation=='unused': source['vertex'].append(dict(x=-100,y=-100,user_ssa_id='unused'))
            elif mutation=='t-junction': source=polygons([[(0,0),(0,256),(256,256),(256,0)],[(256,64),(256,192),(512,192),(512,64)]])
            elif mutation=='blocked-portal': next(l for l in source['linedef'] if l.get('twosided'))['blocking']=True
            with self.subTest(mutation=mutation),self.assertRaises(ValueError): self.compile(source)

    def test_portal_material_and_start_rejection(self):
        for mutation in ('middle','lower','upper','outside','boundary','two-starts','invalid-ceiling','script'):
            source=corridor(); portal=next(l for l in source['linedef'] if l.get('twosided'))
            front=source['sidedef'][portal['sidefront']]
            if mutation=='middle': front['texturemiddle']='SSAWALL'
            elif mutation=='lower': front['texturebottom']='-'
            elif mutation=='upper': front['texturetop']='-'
            elif mutation=='outside': source['thing'][0]['x']=-128
            elif mutation=='boundary': source['thing'][0]['x']=256
            elif mutation=='two-starts': source['thing'].append(dict(source['thing'][0],user_ssa_id='start2'))
            elif mutation=='invalid-ceiling': source['sector'][1]['textureceiling']='SSA256'
            elif mutation=='script': source['sector'][0]['user_ssa_trigger']='maps:trigger/test'
            with self.subTest(mutation=mutation),self.assertRaises(ValueError): self.compile(source)
        source=corridor();source['sector'][1]['textureceiling']='SSA000'
        wod=self.compile(source)['map.wod'];sectors=struct.unpack_from('<I',wod,36)[0]
        self.assertEqual(wod[sectors+20+11],0)

    def test_grid_split_and_non_integer_split(self):
        # Direct BSP test: cyclic convex cells require splitting, independent of
        # authoring texture assignment. Noninteger cuts must never be rounded.
        cells=[(0,[(0,0),(0,6),(2,6),(2,0)]),(1,[(2,4),(2,6),(8,6),(8,4)]),
               (2,[(6,-2),(6,4),(8,4),(8,-2)]),(3,[(0,-2),(0,0),(6,0),(6,-2)]),
               (4,[(2,0),(2,4),(6,4),(6,0)])]
        nodes,leaves=map_compiler.bsp(cells)
        self.assertGreater(len(leaves),len(cells)); self.assertEqual(len(nodes),len(leaves)-1)
        self.assertIsNone(map_compiler.clip([(0,0),(0,3),(3,3),(3,0)],(0,1),(4,2),1))

    def test_triangle_and_nonzero_start_sector(self):
        self.compile(polygons([[(0,0),(0,512),(512,0)]],start=(128,128)))
        source=corridor(); source['thing'][0]['x']=384
        self.assertEqual(struct.unpack_from('<h',self.compile(source)['scene.bin'],40)[0],384)


if __name__=='__main__': unittest.main()
