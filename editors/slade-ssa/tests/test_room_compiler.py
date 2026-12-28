"""Room compilation, deterministic layout, admission and integrity tests."""
import hashlib
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import map_source
import room_compiler


class RoomCompilerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory()
        self.root=Path(self.temp.name)/'project'
        tool.init(self.root,'room')
        tool.new_map(self.root,'first')

    def tearDown(self):
        self.temp.cleanup()

    def compile(self):
        return room_compiler.compile_room(self.root,'room:map/first',tool)

    def test_deterministic_wod_bsp_and_companion(self):
        entries=self.compile()
        self.assertEqual(entries,self.compile())
        wod=entries['map.wod'];scene=entries['scene.bin']
        self.assertEqual(wod[:4],b'WOD0')
        self.assertEqual(struct.unpack_from('<H',wod,4)[0]*4,len(wod))
        self.assertEqual(struct.unpack_from('<9H',wod,6),(0,1,1,1,2,4,4,4,4))
        self.assertEqual(scene[8:40],hashlib.sha256(wod).digest())
        self.assertEqual(struct.unpack_from('<hhH',scene,40),(128,128,16384))
        nodes=struct.unpack_from('<I',wod,40)[0]
        self.assertEqual(struct.unpack_from('<HH',wod,nodes+24),(0x8001,0x8000))
        segments=struct.unpack_from('<I',wod,48)[0]
        self.assertEqual([struct.unpack_from('<H',wod,segments+16*i+6)[0] for i in range(4)],
                         [0,16384,32768,49152])
        out=self.root.parent/'preview.zip'
        room_compiler.export(self.root,'room:map/first',out,tool)
        self.assertEqual(out.read_bytes(),tool.zip_bytes(entries))

    def test_unsupported_geometry_and_gameplay_rejected(self):
        source=map_source.room();path=self.root/'maps/first.udmf'
        for old,new in (('x = 256;','x = 100;',),('x = 128;','x = 20;'),
                        ('heightceiling = 128;','heightceiling = 96;'),
                        ('"SSA008"','"SSA255"'),('blocking = true;','blocking = false;'),
                        ('lightlevel = 255;','lightlevel = 128;'),
                        ('angle = 0;','angle = 0; height = 1;')):
            with self.subTest(new=new):
                path.write_bytes(map_source.encode_source(source.replace(old,new,1)))
                with self.assertRaises(ValueError):self.compile()

    def test_texture_profile_and_existing_output_retained(self):
        out=self.root.parent/'preview.zip'
        out.write_bytes(b'previous build')
        path=self.root/'definitions/material/wall.material.json'
        obj=tool.read_json(path);obj['worldUnitsPerTexel']=1;path.write_bytes(tool.dump(obj))
        with self.assertRaisesRegex(ValueError,'2 world units'):
            room_compiler.export(self.root,'room:map/first',out,tool)
        self.assertEqual(out.read_bytes(),b'previous build')
        with self.assertRaises(ValueError):
            room_compiler.export(self.root,'room:map/first',self.root/'preview.zip',tool)


if __name__=='__main__':unittest.main()
