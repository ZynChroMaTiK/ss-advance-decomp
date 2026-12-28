import io,struct,wave,sys,tempfile,unittest,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,sound_compiler,campaign_compiler,source_mod,package_resolver
from campaign_fixtures import campaign
from texture_fixtures import ROM

def wav(channels=1,rate=48000):
    out=io.BytesIO()
    with wave.open(out,'wb') as w:
        w.setnchannels(channels);w.setsampwidth(2);w.setframerate(rate)
        w.writeframes(b''.join(struct.pack('<h',8000 if i%32<16 else -8000)+(struct.pack('<h',-8000 if i%32<16 else 8000) if channels==2 else b'') for i in range(rate//4)))
    return out.getvalue()

def sounds(root):
    identity=campaign(root)
    for name,loop,spatial in [('shot',False,'mono'),('ambient',True,'mono'),('local',False,'none')]:
        tool.add(root,'sound',name);path=root/f'definitions/sound/{name}.sound.json';obj=tool.read_json(path)
        obj.update(sample=f'sounds/{name}.wav',loop=loop,spatial=spatial,voiceLimit=4)
        tool.write_atomic(root/obj['sample'],wav(2 if spatial=='none' else 1));tool.write_atomic(path,tool.dump(obj))
    tool.add(root,'emitter','hum');path=root/'definitions/emitter/hum.emitter.json';obj=tool.read_json(path)
    obj.update(sound='campaign:sound/ambient',radius=512,activation='event');tool.write_atomic(path,tool.dump(obj))
    path=root/'definitions/map/first.map.json';obj=tool.read_json(path)
    obj['gameplay']={'events':[{'id':'start','delayTicks':2},{'id':'local','delayTicks':4},{'id':'stop','delayTicks':8}]}
    obj['soundEvents']={'start':'campaign:sound/shot','local':'campaign:sound/local'}
    obj['ambientEmitters']=[{'emitter':'campaign:emitter/hum','x':160,'y':128,'z':64,'afterEvent':'start','stopEvent':'stop'}]
    tool.write_atomic(path,tool.dump(obj));m=tool.manifest(root);m['sounds']={'sound/007':'campaign:sound/shot'};tool.write_atomic(root/'mod.json',tool.dump(m))
    return identity

class SoundTests(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory();self.addCleanup(t.cleanup);self.work=Path(t.name);self.root=self.work/'source';self.identity=sounds(self.root)
    def test_pcm_profile_and_invalid_chunks(self):
        data=wav();self.assertEqual(sound_compiler.wave(data)[1:],(48000,1))
        for offset,value in [(20,3),(22,3),(34,8),(32,4)]:
            changed=bytearray(data);struct.pack_into('<H',changed,offset,value)
            with self.assertRaises(ValueError):sound_compiler.wave(changed)
        for data in [wav()[:-1],wav()+b'x',wav(rate=96000)]:
            with self.assertRaises(ValueError):sound_compiler.wave(data)
    def test_compilation_and_source_selection(self):
        entries=campaign_compiler.compile_campaign(self.root,self.identity,tool)
        self.assertEqual(json.loads(entries['campaign.json'])['version'],9)
        self.assertEqual(struct.unpack_from('<4H',entries['sounds.bin'],8),(2,2,1,0))
        self.assertEqual(source_mod.prepare(self.root,ROM,self.work/'cache')['kind'],'graphics')
        self.assertEqual(source_mod.prepare(self.root,ROM,self.work/'cache',self.identity)['kind'],'campaign')
        m=tool.manifest(self.root);del m['sounds'];tool.write_atomic(self.root/'mod.json',tool.dump(m))
        profile=self.work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','version':1,'packages':['source'],'campaign':self.identity,'overrides':{}}))
        linked,_,_=package_resolver.build(profile,tool);self.assertEqual(entries['sounds.bin'],linked['sounds.bin'])
    def test_invalid_bindings_and_positions(self):
        path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path)
        for field,value in [('x',-100),('z',192),('afterEvent','missing')]:
            changed=json.loads(json.dumps(obj));changed['ambientEmitters'][0][field]=value;tool.write_atomic(path,tool.dump(changed))
            with self.assertRaises(ValueError):campaign_compiler.compile_campaign(self.root,self.identity,tool)
    def test_original_policy(self):
        path=self.root/'definitions/sound/shot.sound.json';obj=tool.read_json(path);obj['loop']=True;tool.write_atomic(path,tool.dump(obj))
        with self.assertRaises(ValueError):sound_compiler.original(self.root,tool)

if __name__=='__main__':unittest.main()
