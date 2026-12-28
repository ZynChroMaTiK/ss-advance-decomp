from pathlib import Path
import struct
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import campaign_compiler
import map_source
from map_fixtures import text
from campaign_fixtures import campaign


class CampaignCompilerTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)/'project';self.id=campaign(self.root)
    def tearDown(self):self.temp.cleanup()
    def compile(self):return campaign_compiler.compile_campaign(self.root,self.id,tool)
    def change(self,path,**values):
        path=self.root/path;obj=tool.read_json(path);obj.update(values);path.write_bytes(tool.dump(obj))
    def test_deterministic_route(self):
        a=self.compile();self.assertEqual(a,self.compile());self.assertEqual(sorted(a),['campaign.bin','campaign.json','maps/000.zip','maps/001.zip'])
        self.assertEqual(struct.unpack_from('<HH',a['campaign.bin'],8),(2,1))
        self.assertEqual(struct.unpack_from('<HH',a['campaign.bin'],400),(2,1))
        self.assertEqual(struct.unpack_from('<HH',a['campaign.bin'],536),(2,65535))
    def test_routes_and_unsupported_features(self):
        path='definitions/campaign/main.campaign.json';original=(self.root/path).read_bytes()
        for values in ({'entryMap':'campaign:map/second'},{'maps':['campaign:map/first']},{'chapters':[{}]},{'loadout':{'health':100}}):
            with self.subTest(values=values):
                self.change(path,**values)
                with self.assertRaises(ValueError):self.compile()
                (self.root/path).write_bytes(original)
        self.change('definitions/map/first.map.json',exits={'leave':'campaign:map/first'})
        with self.assertRaises(ValueError):self.compile()
    def test_marker_and_start_rejections(self):
        path=self.root/'maps/first.udmf';original=path.read_bytes()
        for mutation in ('missing','duplicate','start','no-start','wrong-name'):
            parsed=map_source.parse(map_source.read_source(original))
            s={k:parsed[k] for k in ('vertex','linedef','sidedef','sector','thing')}
            if mutation=='missing':del s['sector'][2]['user_ssa_exit']
            elif mutation=='duplicate':s['sector'][1]['user_ssa_exit']='leave'
            elif mutation=='start':s['thing'][0]['x']=640
            elif mutation=='no-start':s['thing']=[]
            else:s['sector'][2]['user_ssa_exit']='unknown'
            path.write_bytes(map_source.encode_source(text(s)))
            with self.subTest(mutation=mutation),self.assertRaises(ValueError):self.compile()
    def test_output_protection(self):
        target=Path(self.temp.name)/'preview.zip';target.write_bytes(b'keep')
        self.change('definitions/map/second.map.json',exits={})
        with self.assertRaises(ValueError):campaign_compiler.export(self.root,self.id,target,tool)
        self.assertEqual(target.read_bytes(),b'keep')
        with self.assertRaises(ValueError):campaign_compiler.export(self.root,self.id,self.root/'bad.zip',tool)
    def test_inventory_reset_flag(self):
        self.change('definitions/campaign/main.campaign.json',inventoryCarry=False)
        self.assertEqual(struct.unpack_from('<H',self.compile()['campaign.bin'],10)[0],0)


if __name__=='__main__':unittest.main()
