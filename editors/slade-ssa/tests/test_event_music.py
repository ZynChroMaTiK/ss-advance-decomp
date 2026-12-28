import struct
from pathlib import Path
import sys, tempfile, unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool, campaign_compiler, runtime_mod, package_resolver
from campaign_fixtures import campaign
from test_xm import module

def event_campaign(root):
    identity=campaign(root)
    for name,gain in (('level',1),('battle',0.5)):
        tool.add(root,'music',name);path=root/f'definitions/music/{name}.music.json';obj=tool.read_json(path)
        obj.update(module=f'music/{name}.xm',gain=gain);tool.write_atomic(root/obj['module'],bytes(module()));tool.write_atomic(path,tool.dump(obj))
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
    obj['music']={'level':'campaign:music/level'}
    obj['gameplay']={'events':[{'id':'battle','delayTicks':2},{'id':'quiet','afterEvents':['battle'],'delayTicks':3},
                               {'id':'resume','afterEvents':['quiet'],'delayTicks':3}]}
    obj['musicEvents']={'battle':'campaign:music/battle','quiet':'','resume':'campaign:music/level'}
    tool.write_atomic(path,tool.dump(obj));return identity

class EventMusicTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name)
        self.root=self.work/'source';self.identity=event_campaign(self.root)
    def test_compile_and_link(self):
        entries=campaign_compiler.compile_campaign(self.root,self.identity,tool)
        blob=entries['music.bin'];self.assertEqual(blob[:8],b'SSAXM002');self.assertEqual(struct.unpack_from('<4H',blob,8),(2,2,3,0))
        self.assertEqual(struct.unpack_from('<4H',blob,24),(0,0,1,0))
        self.assertEqual(struct.unpack_from('<4H',blob,32),(0,1,65535,0))
        pkg=runtime_mod.package(entries,'campaign','campaign','0.1.0','Campaign',tool)
        import json
        self.assertIn('event-music-v1',json.loads(pkg['mod.json'])['requiredCapabilities'])
        profile=self.work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':['source'],'campaign':self.identity,'overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool);self.assertEqual(linked['music.bin'],blob)
    def test_unknown_event_and_wrong_asset(self):
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path)
        for value in ({'absent':'campaign:music/level'},{'battle':'campaign:map/second'}):
            obj['musicEvents']=value;tool.write_atomic(path,tool.dump(obj))
            with self.assertRaises(ValueError):campaign_compiler.compile_campaign(self.root,self.identity,tool)

if __name__=='__main__':unittest.main()
