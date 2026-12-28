import json
from pathlib import Path
import sys
import tempfile
import unittest
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import original_music, runtime_mod, source_mod
from campaign_fixtures import campaign
from texture_fixtures import ROM
from test_xm import module

def soundtrack(root):
    identity=campaign(root)
    tool.add(root,'music','replacement');m=tool.manifest(root);mid=m['id']+':music/replacement'
    obj=tool.read_json(root/m['assets'][mid]);obj['module']='music/replacement.xm'
    tool.write_atomic(root/obj['module'],bytes(module()));tool.write_atomic(root/m['assets'][mid],tool.dump(obj))
    m['soundtrack']={'music/111':mid,'music/132':mid};tool.write_atomic(root/'mod.json',tool.dump(m))
    return identity

class OriginalMusicTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name)
        self.root=self.work/'source';self.identity=soundtrack(self.root)

    def test_source_only_and_combined_and_cache(self):
        entries=original_music.compile_replacements(self.root,ROM,tool)
        self.assertEqual(set(entries),{'original-music.bin','preview.json'})
        package=runtime_mod.package(entries,'graphics','music-test','1.0.0','Music',tool)
        self.assertEqual(json.loads(package['mod.json'])['requiredCapabilities'],['original-xm-v1'])
        result=source_mod.prepare(self.root,ROM,self.work/'cache')
        self.assertEqual(result['kind'],'graphics')
        self.assertTrue(source_mod.prepare(self.root,ROM,self.work/'cache')['cacheHit'])
        self.assertEqual(source_mod.prepare(self.root,ROM,self.work/'cache',self.identity)['kind'],'campaign')

    def test_target_and_type_and_module_rejection(self):
        m=tool.manifest(self.root)
        for key in ('music/109','music/134','music/0111','effect/111'):
            bad=dict(m,soundtrack={key:next(iter(m['soundtrack'].values()))})
            with self.assertRaises(ValueError):original_music.validate_mapping(bad)
        mid=m['soundtrack']['music/111'];obj=tool.read_json(self.root/m['assets'][mid])
        for gain in (-1,4.01):
            obj['gain']=gain;tool.write_atomic(self.root/m['assets'][mid],tool.dump(obj))
            with self.assertRaises(ValueError):original_music.compile_bank(self.root,tool)
        obj['gain']=1;tool.write_atomic(self.root/m['assets'][mid],tool.dump(obj));tool.write_atomic(self.root/obj['module'],b'bad')
        with self.assertRaises(ValueError):original_music.compile_bank(self.root,tool)

    def test_legacy_package_cannot_carry_bank(self):
        with self.assertRaises(ValueError):runtime_mod.package({'original-music.bin':b'bad'},'campaign','music-test','1.0.0','Music',tool,version=1)

if __name__=='__main__':unittest.main()
