import hashlib,json,os,struct,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import arena_editor,mod_browser,source_mod,ssa_tool as tool,runtime_mod
from test_arena_items import item_fixture
from campaign_fixtures import campaign
from texture_fixtures import ROM

ROW=12+64+4096+1024+4096+128
def records(data):
    assert data[:8]==b'SSAMENU4';mods,count=struct.unpack_from('<II',data,8);start=16+mods*196
    assert len(data)==start+ROW*count
    return [data[start+i*ROW:start+(i+1)*ROW] for i in range(count)]
def path(row):return Path(row[76:4172].decode('utf-16-le').split('\0',1)[0])

class ArenaDiscoveryTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.work=Path(self.tmp.name)
        self.mods=self.work/'mods';self.mods.mkdir();self.source=self.work/'source';item_fixture(self.source);self.cache=self.work/'cache'
    def scan(self,**kw):return mod_browser.discover(self.mods,ROM,self.cache,arenas=True,**kw)
    def test_source_gro_and_runtime_have_identical_packages(self):
        source=self.mods/'arena.gro';tool.pack(self.source,source);data=self.scan(lease_pid=os.getpid());rows=records(data)
        self.assertEqual(len(rows),1);self.assertEqual(struct.unpack_from('<III',rows[0]),(0,4,0))
        prepared=path(rows[0]);self.assertTrue(prepared.is_file());self.assertIn('.prepared-v2',str(prepared))
        exported=self.work/'arena.ssamod';arena_editor.export(self.source,'arena:map/first',exported,tool,runtime=True)
        self.assertEqual(prepared.read_bytes(),exported.read_bytes())
        folder=self.mods/'folder';tool.unpack(source,folder);source.unlink()
        self.assertEqual(path(records(self.scan(lease_pid=os.getpid()))[0]).read_bytes(),exported.read_bytes())
        self.mods=self.work/'runtime';self.mods.mkdir();source=self.mods/'arena.ssamod';source.write_bytes(exported.read_bytes());row=records(self.scan())[0]
        self.assertEqual(path(row),source);self.assertEqual(row[-128:],bytes(128))
        with zipfile.ZipFile(prepared) as z:self.assertEqual(json.loads(z.read('mod.json'))['kind'],'arena')
    def test_packaged_cache_is_distinct_from_preview_and_warm(self):
        preview=source_mod.prepare(self.source,ROM,self.cache,arena_id='arena:map/first')
        with source_mod.frozen_source(self.source,ROM,self.cache) as (_,compile_choice):
            package=compile_choice(arena_id='arena:map/first',arena_package=True)
            warm=compile_choice(arena_id='arena:map/first',arena_package=True)
            with self.assertRaises(ValueError):compile_choice(arena_package=True)
        self.assertEqual(package['kind'],'arena');self.assertNotEqual(preview['key'],package['key']);self.assertTrue(warm['cacheHit'])
        self.assertNotEqual(Path(preview['path']).read_bytes(),Path(package['path']).read_bytes())
    def test_disabled_sources_do_not_compile(self):
        tool.pack(self.source,self.mods/'arena.gro');key=hashlib.sha256(b'arena').digest()
        with patch.object(source_mod,'_prepare_frozen',side_effect=AssertionError('disabled compiled')):data=self.scan(disabled={key})
        self.assertEqual(records(data),[]);self.assertEqual(struct.unpack_from('<I',data,208)[0],1);self.assertFalse(self.cache.exists())
    def test_duplicate_runtime_source_id_and_invalid_mod_isolation(self):
        arena_editor.export(self.source,'arena:map/first',self.mods/'a.ssamod',tool,runtime=True);tool.pack(self.source,self.mods/'b.gro')
        (self.mods/'c.ssamod').write_bytes(b'broken')
        data=self.scan();self.assertEqual(struct.unpack_from('<II',data,8),(3,1));self.assertIn(b'Duplicate installed mod ID',data)
        self.assertEqual(len(records(data)),1)
    def test_multiple_arenas_one_snapshot(self):
        p=self.source/'definitions/map/first.map.json';obj=tool.read_json(p);obj['id']='arena:map/second';obj['gameplay']['title']='Second arena'
        m=tool.manifest(self.source);m['assets'][obj['id']]='definitions/map/second.map.json';tool.write_atomic(self.source/m['assets'][obj['id']],tool.dump(obj));tool.save_manifest(self.source,m)
        tool.pack(self.source,self.mods/'arena.gro')
        with patch.object(source_mod,'snapshot',wraps=source_mod.snapshot) as snap:data=self.scan()
        self.assertEqual(snap.call_count,1);rows=records(data);self.assertEqual(len(rows),2);self.assertIn(b'Second arena',rows[1]);self.assertNotEqual(path(rows[0]),path(rows[1]))
    def test_legacy_discovery_and_campaign_payload_unchanged(self):
        arena_editor.export(self.source,'arena:map/first',self.mods/'arena.ssamod',tool,runtime=True)
        old=mod_browser.discover(self.mods,ROM,self.cache);self.assertEqual(old,b'SSAMENU1'+bytes(8))
        (self.mods/'arena.ssamod').unlink();project=self.work/'campaign';campaign(project);tool.pack(project,self.mods/'campaign.gro')
        old=mod_browser.discover(self.mods,ROM,self.cache,reload_sources=True);new=self.scan()
        self.assertEqual(old[:8],b'SSAMENU3');self.assertEqual(old[8:],new[8:]);self.assertEqual(struct.unpack_from('<I',records(new)[0],4)[0],1)
    def test_mixed_campaign_drafts_preserve_existing_discovery(self):
        project=self.work/'campaign';campaign(project);m=tool.manifest(project)
        # An unrelated arena draft must not invalidate a playable campaign.
        m['assets']['campaign:map/arena-draft']='definitions/map/arena-draft.map.json'
        original=next(tool.read_json(project/p) for k,p in m['assets'].items() if ':map/' in k and 'arena-draft' not in k)
        obj=dict(original,id='campaign:map/arena-draft',gameplay={'arenaRespawn':99});tool.write_atomic(project/m['assets'][obj['id']],tool.dump(obj));tool.save_manifest(project,m)
        tool.pack(project,self.mods/'campaign.gro');old=mod_browser.discover(self.mods,ROM,self.cache,reload_sources=True);new=self.scan()
        self.assertEqual(old[8:],new[8:]);self.assertEqual(len(records(new)),1)
    def test_choice_limit_rejects_before_compile(self):
        m=tool.manifest(self.source);obj=tool.read_json(self.source/'definitions/map/first.map.json')
        for i in range(64):
            identity=f'arena:map/extra{i}';p=f'definitions/map/extra{i}.map.json';m['assets'][identity]=p;tool.write_atomic(self.source/p,tool.dump(dict(obj,id=identity)))
        tool.save_manifest(self.source,m);tool.pack(self.source,self.mods/'arena.gro')
        with patch.object(source_mod,'_prepare_frozen',side_effect=AssertionError('overflow compiled')):data=self.scan()
        self.assertEqual(records(data),[]);self.assertIn(b'at most 64 installed content choices',data)

if __name__=='__main__':unittest.main()
