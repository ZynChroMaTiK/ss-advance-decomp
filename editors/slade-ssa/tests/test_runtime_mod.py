import hashlib
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import runtime_mod
import ssa_tool as tool
from campaign_fixtures import campaign
from link_fixtures import linked
from texture_fixtures import project,ROM

class RuntimeModTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.work=Path(self.temp.name)
        self.root=self.work/'project';self.id=campaign(self.root);self.output=self.work/'test.ssamod'
    def export(self):return runtime_mod.export(self.root,self.output,tool,self.id)
    def read(self):
        with zipfile.ZipFile(self.output) as z:
            self.assertFalse(any(name.endswith('.zip') for name in z.namelist()))
            m=json.loads(z.read('mod.json'));p={name:z.read(name) for name in z.namelist() if name!='mod.json'}
            self.assertEqual(m['version'],2);self.assertEqual(m['payload'],'content/')
            self.assertEqual(runtime_mod.content_digest(p),m['payloadSha256'])
            return m,p
    def test_campaign_export_is_reproducible(self):
        self.export();first=self.output.read_bytes();m,p=self.read();self.export()
        self.assertEqual(first,self.output.read_bytes());self.assertEqual(m['kind'],'campaign')
        self.assertEqual(m['requiredCapabilities'],runtime_mod.CAPS['campaign'])
        self.assertIn('content/campaign.bin',p)
        self.assertIn('content/maps/000/map.wod',p)
    def test_linked_export_preserves_lock(self):
        work=self.work/'linked';work.mkdir();profile=linked(work)
        runtime_mod.export(profile,self.output,tool);m,p=self.read();self.assertEqual(m['id'],'campaign')
        self.assertEqual(json.loads(p['content/content.lock.json'])['order'],['campaign','patch'])
    def test_legacy_export_and_flat_hash(self):
        from campaign_compiler import compile_campaign
        entries=compile_campaign(self.root,self.id,tool)
        legacy=runtime_mod.package(entries,'campaign','campaign','0.1.0','Campaign',tool,version=1)
        self.assertEqual(set(legacy),{'mod.json','content.zip'})
        self.assertEqual(hashlib.sha256(legacy['content.zip']).hexdigest(),json.loads(legacy['mod.json'])['payloadSha256'])
        flat=runtime_mod.flatten(entries);digest=runtime_mod.content_digest(flat)
        self.assertEqual(digest,runtime_mod.content_digest(dict(reversed(list(flat.items())))))
        flat['content/maps/000/scene.bin']+=b'changed'
        self.assertNotEqual(digest,runtime_mod.content_digest(flat))
    def test_invalid_metadata_retains_output(self):
        path=self.root/'mod.json';original=tool.read_json(path);self.output.write_bytes(b'previous')
        for field,value in [('title',''),('title','x'*128),('title','nonascii\u00e9'),('release','01.2.3'),('release','1.2'),('release','1.2.1000000')]:
            obj=dict(original);obj[field]=value;path.write_bytes(tool.dump(obj))
            with self.assertRaises(ValueError):self.export()
            self.assertEqual(self.output.read_bytes(),b'previous')
    def test_output_and_mode_guards(self):
        with self.assertRaises(ValueError):runtime_mod.export(self.root,self.root/'bad.ssamod',tool,self.id)
        with self.assertRaises(ValueError):runtime_mod.export(self.root,self.work/'bad.zip',tool,self.id)
        with self.assertRaises(ValueError):runtime_mod.export(self.root,self.output,tool)
        with self.assertRaises(ValueError):runtime_mod.export(self.root,self.output,tool,self.id,ROM)
        work=self.work/'linked';work.mkdir();profile=linked(work)
        with self.assertRaises(ValueError):runtime_mod.export(profile,work/'campaign/bad.ssamod',tool)
    @unittest.skipUnless(ROM.exists(),'local original ROM required')
    def test_original_texture_export(self):
        root=project(self.work/'textures',count=1)
        runtime_mod.export(root,self.output,tool,rom=ROM);m,p=self.read()
        self.assertEqual(m['kind'],'graphics');self.assertEqual(m['requiredCapabilities'],['original-graphics-v1'])
        self.assertEqual(set(p),{'content/graphics.bin','content/preview.json'})
        with self.assertRaises(ValueError):runtime_mod.export(root,self.output,tool)
        with self.assertRaises(ValueError):runtime_mod.export(root,self.output,tool,'x:campaign/main',ROM)
