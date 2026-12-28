import hashlib,os,sys,tempfile,time,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool,source_mod,asset_cache,map_compiler,map_source
from campaign_fixtures import campaign
from texture_fixtures import ROM
from png_profile import encode


@unittest.skipUnless(ROM.exists(),'local original ROM required')
class AssetCacheTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.work=Path(self.temp.name);self.root=self.work/'source';self.cache=self.work/'cache';self.id=campaign(self.root)
    def prepare(self):return source_mod.prepare(self.root,ROM,self.cache)
    def edit(self,name):
        path=self.root/f'maps/{name}.udmf';source=map_source.parse(map_source.read_source(path.read_bytes()))
        source={k:v for k,v in source.items() if isinstance(v,list)}
        source['thing'][0]['angle']=90;path.write_bytes(map_source.encode_source(__import__('map_fixtures').text(source)))
    def test_transitive_invalidation_and_metadata_reuse(self):
        first=self.prepare();self.assertEqual(first['artifacts']['mapMisses'],2);self.assertEqual(first['artifacts']['materialMisses'],1)
        self.edit('first');changed=self.prepare();self.assertEqual(changed['artifacts']['mapMisses'],1);self.assertEqual(changed['artifacts']['mapHits'],1)
        self.assertEqual(changed['artifacts']['materialMisses'],0)
        # A shared material image affects both maps; declaration-only prose does not.
        colors=tool.read_json(self.root/'definitions/palette/main.palette.json')['colors']
        tool.write_atomic(self.root/'images/wall.png',encode(64,64,bytes([6])*4096,colors))
        changed=self.prepare();self.assertEqual(changed['artifacts']['mapMisses'],2);self.assertEqual(changed['artifacts']['materialMisses'],1)
        manifest=tool.manifest(self.root);manifest['title']='Renamed';tool.save_manifest(self.root,manifest)
        self.assertEqual(self.prepare()['artifacts']['mapHits'],2)
        self.assertTrue(self.prepare()['cacheHit'])
    def test_corruption_swaps_and_compiler_invalidation(self):
        self.prepare();artifacts=sorted((self.cache/'.artifacts-v1').glob('*.bin'));data=[p.read_bytes() for p in artifacts]
        for path,value in zip(artifacts,data[1:]+data[:1]):path.write_bytes(value)
        manifest=tool.manifest(self.root);manifest['title']='Miss';tool.save_manifest(self.root,manifest)
        self.assertEqual(self.prepare()['artifacts']['mapMisses'],2)
        with patch.object(source_mod,'compiler_digest',return_value='next-compiler'):
            self.assertEqual(self.prepare()['artifacts']['mapMisses'],2)
    def test_invalid_source_is_never_hidden_by_artifact_hit(self):
        self.prepare();path=self.root/'definitions/material/wall.material.json';obj=tool.read_json(path)
        obj['image']='../escape.png';tool.write_atomic(path,tool.dump(obj))
        with self.assertRaises(ValueError):self.prepare()
    def test_cleanup_only_prunes_owned_artifacts_and_keeps_live_returned_bytes(self):
        self.prepare();folder=self.cache/'.artifacts-v1';files=list(folder.glob('*.bin'))
        sentinel=folder/'notes.txt';sentinel.write_bytes(b'user file');old=time.time()-asset_cache.MAX_AGE-100
        for path in files:os.utime(path,(old,old))
        outputs={p:p.read_bytes() for p in self.cache.glob('*/*/content.bin')}
        self.edit('first');result=self.prepare()
        self.assertGreater(result['artifacts']['pruned'],0);self.assertEqual(sentinel.read_bytes(),b'user file')
        self.assertTrue(all(path.read_bytes()==data for path,data in outputs.items()))
        self.assertEqual((folder/'owner').read_bytes(),asset_cache.OWNER)
    def test_cleanup_size_count_bounds_and_unknown_directory(self):
        self.prepare();self.edit('first')
        with patch.object(asset_cache,'MAX_ENTRIES',1):result=self.prepare()
        self.assertGreater(result['artifacts']['pruned'],0);self.assertEqual(len(list((self.cache/'.artifacts-v1').glob('*.bin'))),1)
        (self.cache/'.artifacts-v1'/'owner').write_bytes(b'not owned')
        self.edit('second')
        with self.assertRaisesRegex(ValueError,'owner'):self.prepare()


if __name__=='__main__':unittest.main()
