"""Source arena preparation shares snapshots/leases, never campaign cache entries."""
import json,os,struct,subprocess,sys,tempfile,time,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import source_mod,prepared_cache,map_compiler,ssa_tool as tool
from test_arena_items import item_fixture
from texture_fixtures import ROM

class ArenaSourceTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.work=Path(self.tmp.name);self.root=self.work/'source with spaces';self.cache=self.work/'cache'
        item_fixture(self.root);self.id='arena:map/first'
    def prepare(self,path=None,**kw):
        return source_mod.prepare(path or self.root,ROM,self.cache,arena_id=self.id,**kw)
    def test_folder_gro_exact_bytes_and_warm_no_write(self):
        expected=tool.zip_bytes(map_compiler.compile_arena(self.root,self.id,tool))
        first=self.prepare();self.assertEqual(first['kind'],'arena-preview');self.assertEqual(first['level'],0)
        self.assertEqual(Path(first['path']).read_bytes(),expected)
        archive=self.work/'source.gro';tool.pack(self.root,archive)
        before={str(p):p.stat().st_mtime_ns for p in self.cache.rglob('*') if p.is_file()}
        second=self.prepare(archive);self.assertTrue(second['cacheHit']);self.assertEqual(first['path'],second['path'])
        self.assertEqual(before,{str(p):p.stat().st_mtime_ns for p in self.cache.rglob('*') if p.is_file()})
    def test_explicit_map_choice_has_separate_cache_key(self):
        rel=tool.add(self.root,'map','second');path=self.root/rel
        obj=tool.read_json(self.root/'definitions/map/first.map.json');obj['id']='arena:map/second';tool.write_atomic(path,tool.dump(obj))
        first=self.prepare();self.id=obj['id'];second=self.prepare()
        self.assertNotEqual(first['key'],second['key']);self.assertEqual(Path(first['path']).read_bytes(),Path(second['path']).read_bytes())
        with self.assertRaises(ValueError):source_mod.prepare(self.root,ROM,self.cache)
    def test_invalid_edited_source_never_falls_back(self):
        old=self.prepare();path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']['arenaRespawn']=99
        tool.write_atomic(path,tool.dump(obj))
        with self.assertRaises(ValueError):self.prepare()
        self.assertTrue(Path(old['path']).is_file())
    def test_corrupt_cached_payload_rebuilds(self):
        first=self.prepare();expected=Path(first['path']).read_bytes();Path(first['path']).write_bytes(b'broken')
        second=self.prepare();self.assertFalse(second['cacheHit']);self.assertEqual(Path(second['path']).read_bytes(),expected)
    def test_snapshot_is_immutable_until_next_launch(self):
        with source_mod.frozen_source(self.root,ROM,self.cache) as (_,compile_choice):
            path=self.root/'definitions/map/first.map.json';obj=tool.read_json(path);obj['gameplay']['title']='Revised arena';tool.write_atomic(path,tool.dump(obj))
            first=compile_choice(arena_id=self.id)
        second=self.prepare();self.assertNotEqual(first['key'],second['key']);self.assertNotEqual(Path(first['path']).read_bytes(),Path(second['path']).read_bytes())
    def test_reader_lease_protects_generation(self):
        first=self.prepare(lease_pid=os.getpid());directory=Path(first['path']).parent
        lease=json.loads((directory/f'lease-{os.getpid()}.json').read_text())
        self.assertEqual(lease['birth'],prepared_cache.process_token(os.getpid()))
        with patch.object(prepared_cache,'MAX_BYTES',0),patch.object(prepared_cache,'MAX_GENERATIONS',0):
            result=prepared_cache.prune(self.cache,tool,source_mod.locked,now=time.time()+120)
        self.assertTrue(Path(first['path']).exists());self.assertGreaterEqual(result['pinned'],1)
    def test_reject_conflicting_choices_and_unsafe_cache(self):
        with self.assertRaises(ValueError):self.prepare(campaign_id='arena:campaign/main')
        with self.assertRaises(ValueError):source_mod.prepare(self.root,ROM,self.root/'cache',arena_id=self.id)
        profile=self.work/'linked.json';tool.write_atomic(profile,tool.dump({'format':'ssa.build-profile','packages':[str(self.root)],'campaign':'arena:campaign/main'}))
        with self.assertRaises(ValueError):self.prepare(profile)
        self.id='arena:map/missing'
        with self.assertRaises(ValueError):self.prepare()
    def test_rom_rechecked_and_replacements_rejected(self):
        self.prepare();wrong=self.work/'wrong.gba';wrong.write_bytes(b'wrong')
        with self.assertRaises(ValueError):source_mod.prepare(self.root,wrong,self.cache,arena_id=self.id)
        m=tool.manifest(self.root);m['soundtrack']={'music/110':'arena:music/unavailable'};tool.save_manifest(self.root,m)
        with self.assertRaises(ValueError):self.prepare()
    def test_cli_receipt_is_private_arena_kind(self):
        receipt=self.work/'receipt.bin'
        r=subprocess.run([sys.executable,str(Path(source_mod.__file__)),str(self.root),'--rom',str(ROM),'--cache-dir',str(self.cache),
                          '--arena-id',self.id,'--receipt',str(receipt),'--lease-pid',str(os.getpid())],capture_output=True,text=True)
        self.assertEqual(r.returncode,0,r.stderr);data=receipt.read_bytes()
        self.assertEqual(data[:16],b'SSASRC01'+struct.pack('<II',4,0));self.assertEqual(data[-2:],b'\0\0')
        self.assertTrue(Path(data[16:-2].decode('utf-16-le')).is_file())

if __name__=='__main__':unittest.main()
