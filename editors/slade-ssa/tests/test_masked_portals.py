import copy
import io
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zipfile
sys.path[:0]=[str(Path(__file__).resolve().parents[1]/'backend')]
import ssa_tool as tool
import map_compiler,map_source,runtime_mod
from fence_fixtures import populate
from map_fixtures import text


class MaskedPortals(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'project'
        tool.init(self.root,'fences');tool.new_map(self.root,'first');self.source,self.mat=populate(self.root,tool)
    def tearDown(self):self.temp.cleanup()
    def compile(self):return map_compiler.compile_map(self.root,'fences:map/first',tool)
    def test_compilation_and_collision_flag(self):
        result=self.compile();self.assertEqual(result,self.compile());self.assertEqual(result['scene.bin'][:8],b'SSAMAP03')
        self.assertEqual(json.loads(result['preview.json'])['version'],3);self.assertEqual(result['scene.bin'][50:52],b'\0\0')
        wod=result['map.wod'];offset=struct.unpack_from('<I',wod,56)[0]
        self.assertEqual(sum(struct.unpack_from('<H',wod,offset+40*i+26)[0]==5 for i in range(10)),2)
        for line in self.source['linedef']:
            if line.get('twosided'):line['blocking']=False
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        with self.assertRaisesRegex(ValueError,'passable screens'):self.compile()
        for line in self.source['linedef']:
            if line.get('twosided'):line.update(blocking=True,dontpegbottom=True)
        tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(self.source)))
        with self.assertRaisesRegex(ValueError,'low railings'):self.compile()
    def test_reject_invalid_material_assignment(self):
        for change in ('one-sided','opaque-reuse','offset','unpaired'):
            src=copy.deepcopy(self.source);portal=next(l for l in src['linedef'] if l.get('twosided'))
            if change=='one-sided':src['sidedef'][0]['texturemiddle']='FENCE'
            if change=='opaque-reuse':src['sidedef'][portal['sidefront']]['texturetop']='FENCE'
            if change=='offset':src['sidedef'][portal['sideback']]['offsety']=1
            if change=='unpaired':src['sidedef'][portal['sideback']]['texturemiddle']='-'
            tool.write_atomic(self.root/'maps/first.udmf',map_source.encode_source(text(src)))
            with self.subTest(change=change),self.assertRaises(ValueError):self.compile()
    def test_sprite_combination_and_capabilities(self):
        populate(self.root,tool,True,True);entries=self.compile()
        self.assertEqual(entries['scene.bin'][50:52],b'\x01\0')
        package=runtime_mod.package({'maps/000.zip':tool.zip_bytes(entries)},'campaign','fences','0.1.0','Fence test',tool)
        caps=json.loads(package['mod.json'])['requiredCapabilities']
        self.assertIn('masked-portals-v1',caps);self.assertIn('static-sprites-v1',caps)


if __name__=='__main__':unittest.main()
