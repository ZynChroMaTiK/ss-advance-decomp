"""Wide movers keep legacy bytes and carry high switch/event target bits."""
import copy,struct,sys,unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
from gameplay_compiler import compile_gameplay

class ExtendedMovers(unittest.TestCase):
    def compile(self,count,wide=True,profile='sector-tree'):
        movers=[dict(sector=i,kind='door',upper=224) for i in range(count)]
        obj=dict(sky='',netricsa='',spatialProfile=profile,gameplay=dict(movers=movers,
            switches=[dict(id='gate',line=0,onTexture='ON',movers=[count-1])],
            events=[dict(id='event',movers=[count-1])]))
        cells=[(i,[(i*256,0),(i*256+128,0),(i*256+128,128),(i*256,128)]) for i in range(count)]
        sectors=[dict(heightfloor=0,heightceiling=256) for _ in range(count+1)]
        return compile_gameplay(None,obj,None,None,cells,sectors,None,
            [dict(sidefront=0,sideback=-1)],[dict(sector=count,texturemiddle='OFF')],['OFF','ON'],wide)
    def test_high_target_bits(self):
        for count in (17,25):
            data=self.compile(count);bit=1<<(count-1)
            self.assertEqual(struct.unpack_from('<H',data,data.index(b'SSAMOVE2')+8)[0],count)
            self.assertEqual(struct.unpack_from('<I',data,data.index(b'SSASWCH2')+20)[0],bit)
            self.assertEqual(struct.unpack_from('<I',data,data.index(b'SSAEVNT2')+24)[0],bit)
    def test_legacy_blocks_and_profile_limits(self):
        for count in (8,16):
            data=self.compile(count)
            for magic in (b'SSAMOVE1',b'SSASWCH1',b'SSAEVNT1'):self.assertIn(magic,data)
            self.assertEqual(data,self.compile(count,False,'sector-tree'))
        for count,wide,profile in ((26,True,'sector-tree'),(17,False,'sector-tree'),(9,False,'bsp')):
            with self.assertRaises(ValueError):self.compile(count,wide,profile)

if __name__=='__main__':unittest.main()
