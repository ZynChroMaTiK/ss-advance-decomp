import hashlib,json,os,struct,sys,tempfile,unittest
from unittest.mock import patch
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
import mod_browser
import package_resolver
from campaign_fixtures import campaign
from texture_fixtures import ROM
class BrowserTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.root=Path(temp.name)
        self.mods=self.root/'mods';self.mods.mkdir();self.source=self.root/'source';campaign(self.source)
    def scan(self):return mod_browser.discover(self.mods,ROM,self.root/'cache')
    def test_empty_and_missing_folder(self):
        self.assertEqual(self.scan(),b'SSAMENU1'+bytes(8))
        self.assertEqual(mod_browser.discover(self.root/'missing',ROM),b'SSAMENU1'+bytes(8))
    def test_loose_campaign_edits_are_picked_up_without_repacking(self):
        folder=self.mods/'Working copy'
        self.source.rename(folder)
        (self.mods/'unrelated').mkdir()
        def discover():
            data=mod_browser.discover(self.mods,ROM,self.root/'cache',arenas=True)
            self.assertEqual(data[:16],b'SSAMENU4'+struct.pack('<II',1,1))
            entry=data[16+196:]
            self.assertEqual(struct.unpack_from('<III',entry),(0,1,2))
            origin=entry[76+4096+16*64:][:4096].decode('utf-16-le').rstrip('\0')
            self.assertEqual(Path(origin),folder.resolve())
            return data[16:48],entry[12:76].rstrip(b'\0'),entry[76:76+4096]
        key,title,compiled=discover()
        self.assertEqual(title,b'Two-map campaign')
        definition=folder/'definitions/campaign/main.campaign.json'
        obj=tool.read_json(definition)
        obj['title']='Edited campaign'
        tool.write_atomic(definition,tool.dump(obj))
        edited_key,edited_title,edited_compiled=discover()
        self.assertEqual((edited_key,edited_title),(key,b'Edited campaign'))
        self.assertNotEqual(edited_compiled,compiled)
    def test_bad_mod_isolated_and_valid_campaign_has_names(self):
        tool.pack(self.source,self.mods/'good.gro');(self.mods/'broken.gro').write_bytes(b'broken')
        data=self.scan();self.assertEqual(struct.unpack_from('<II',data,8),(2,1))
        self.assertTrue(data[16+96:16+192].rstrip(b'\0'))
        entry=16+2*192;self.assertEqual(struct.unpack_from('<III',data,entry),(1,1,2))
        self.assertTrue(data[entry+4172:entry+4236].rstrip(b'\0'))
        self.assertEqual(data,self.scan())
    def test_archive_rename_keeps_mod_identity_and_catalogue(self):
        archive=self.mods/'campaign.ssm';tool.pack(self.source,archive)
        before=self.scan();archive.rename(archive.with_suffix('.GRO'))
        self.assertEqual(before,self.scan())
    def test_duplicate_id_rejected(self):
        tool.pack(self.source,self.mods/'a.gro');tool.pack(self.source,self.mods/'b.gro')
        data=self.scan();self.assertEqual(struct.unpack_from('<II',data,8),(2,1))
        self.assertIn(b'Duplicate installed mod ID',data[16+192:16+384])
    def test_progress_with_invalid_mod_and_cache_hit(self):
        tool.pack(self.source,self.mods/'good.gro');(self.mods/'broken.gro').write_bytes(b'broken')
        for _ in range(2):
            events=[]
            data=mod_browser.discover(self.mods,ROM,self.root/'cache',lambda *event:events.append(event))
            self.assertEqual(struct.unpack_from('<II',data,8),(2,1))
            self.assertEqual(events[0][:2],(0,2));self.assertEqual(events[-1][:2],(2,2))
            self.assertEqual([e[0] for e in events],sorted(e[0] for e in events))
            self.assertTrue(all(0<=e[0]<=e[1]==2 and e[2] for e in events))
            self.assertTrue(any(e[2]=='broken' for e in events))
            self.assertTrue(any(e[2]==tool.manifest(self.source)['title'] for e in events))
    def test_multiple_campaigns_in_one_mod(self):
        m=tool.manifest(self.source);key=next(k for k in m['assets'] if ':campaign/' in k)
        definition=tool.read_json(self.source/m['assets'][key]);new=key+'-second';definition['id']=new;definition['title']='Second campaign'
        m['assets'][new]='campaigns/another.json';tool.write_atomic(self.source/'campaigns/another.json',tool.dump(definition))
        tool.write_atomic(self.source/'mod.json',tool.dump(m));tool.pack(self.source,self.mods/'both.gro')
        for _ in range(2):
            with patch.object(package_resolver,'snapshot',wraps=package_resolver.snapshot) as snapshot:
                data=self.scan()
                self.assertEqual(snapshot.call_count,1)
            self.assertEqual(struct.unpack_from('<II',data,8),(1,2));self.assertIn(b'Second campaign',data)
        managed=self.root/'managed'
        data=mod_browser.discover(self.mods,ROM,managed,lease_pid=os.getpid())
        self.assertEqual(struct.unpack_from('<II',data,8),(1,2))
        leases=list(managed.glob(f'.prepared-v2/*/*/lease-{os.getpid()}.json'))
        self.assertEqual(len(leases),2)
        import prepared_cache
        self.assertTrue(all(tool.read_json(p)['birth']==prepared_cache.process_token(os.getpid()) for p in leases))
    def test_disabled_source_never_compiles_or_creates_cache(self):
        archive=self.mods/'campaign.gro';tool.pack(self.source,archive)
        key=hashlib.sha256(tool.manifest(self.source)['id'].encode()).digest()
        with patch.object(mod_browser.source_mod,'_prepare_frozen',side_effect=AssertionError('disabled compiled')):
            data=mod_browser.discover(self.mods,ROM,self.root/'cache',disabled={key},lease_pid=os.getpid())
        self.assertEqual(data[:8],b'SSAMENU2');self.assertEqual(struct.unpack_from('<II',data,8),(1,0))
        self.assertEqual(len(data),16+196);self.assertEqual(struct.unpack_from('<I',data,208)[0],1)
        self.assertFalse((self.root/'cache').exists())
        enabled=mod_browser.discover(self.mods,ROM,self.root/'cache',disabled=set())
        self.assertEqual(struct.unpack_from('<II',enabled,8),(1,1))
        self.assertEqual(struct.unpack_from('<I',enabled,208)[0],0)
        # Re-enabling must inspect current content, not trust the old catalogue.
        archive.write_bytes(b'changed invalid source')
        rejected=mod_browser.discover(self.mods,ROM,self.root/'cache',disabled=set())
        self.assertEqual(struct.unpack_from('<II',rejected,8),(1,0))
        self.assertTrue(rejected[112:208].rstrip(b'\0'))
    def test_disabled_duplicate_and_malformed_source_still_rejected(self):
        tool.pack(self.source,self.mods/'a.gro');tool.pack(self.source,self.mods/'b.gro')
        (self.mods/'bad.gro').write_bytes(b'bad')
        key=hashlib.sha256(tool.manifest(self.source)['id'].encode()).digest()
        data=mod_browser.discover(self.mods,ROM,self.root/'cache',disabled={key})
        self.assertEqual(struct.unpack_from('<II',data,8),(3,0))
        self.assertEqual([struct.unpack_from('<I',data,208+196*i)[0] for i in range(3)],[1,0,0])
        self.assertIn(b'Duplicate installed mod ID',data)
    def test_disabled_handoff_bounds(self):
        path=self.root/'disabled';key=bytes(range(32))
        path.write_bytes(b'SSADIS01'+struct.pack('<I',1)+key)
        self.assertEqual(mod_browser.disabled_keys(path),{key})
        for data in (b'',b'SSADIS01'+struct.pack('<I',129)+key*129,
                     b'SSADIS01'+struct.pack('<I',2)+key*2,
                     b'SSADIS01'+struct.pack('<I',1)+key+b'extra'):
            path.write_bytes(data)
            with self.assertRaises(ValueError):mod_browser.disabled_keys(path)
if __name__=='__main__':unittest.main()
