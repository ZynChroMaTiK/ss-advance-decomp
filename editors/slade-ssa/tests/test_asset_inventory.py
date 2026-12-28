"""Large-mod eviction must not enumerate the whole disk cache per image."""
import os,sys,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import asset_cache as cache,source_mod,ssa_tool as tool
import png_profile as png


class ArtifactInventoryTests(unittest.TestCase):
    def setUp(self):
        temporary=tempfile.TemporaryDirectory();self.addCleanup(temporary.cleanup)
        self.root=Path(temporary.name)
    def session(self):return cache.session(self.root,'inventory-test',tool,source_mod.locked)
    def put(self,key):return cache.bytes_result('graphics',key,lambda:key.encode())
    def test_large_working_set_does_not_rescan_and_stays_bounded(self):
        with self.session() as state,patch.object(cache,'MAX_ENTRIES',32):
            self.put('seed') # Initial owner/inventory enumeration precedes measurement.
            with patch.object(cache.os,'scandir',wraps=os.scandir) as scan:
                for i in range(160):
                    key=str(i);self.assertEqual(self.put(key),key.encode())
                    self.assertLessEqual(len(state['inventory']),32)
                self.assertEqual(sum(Path(call.args[0])==state['root'] for call in scan.call_args_list),0)
            self.assertEqual(state['pruned'],129)
            self.assertEqual(len(list(state['root'].glob('*.bin'))),32)
    def test_other_session_publication_refreshes_inventory(self):
        with self.session() as first,patch.object(cache,'MAX_ENTRIES',2):
            self.put('first')
            with self.session():self.put('second');self.put('third')
            with patch.object(cache.os,'scandir',wraps=os.scandir) as scan:
                self.put('fourth')
                self.assertEqual(sum(Path(call.args[0])==first['root'] for call in scan.call_args_list),1)
            self.assertEqual(set(first['inventory']),{p.name for p in first['root'].glob('*.bin')})
            self.assertEqual(len(first['inventory']),2)
    def test_bytes_revalidated_even_with_inventory_hit(self):
        with self.session() as state:
            self.put('first');path=next(state['root'].glob('*.bin'))
            path.write_bytes(b'corrupt')
            self.assertEqual(self.put('first'),b'first')
            self.assertEqual(state['graphicsMisses'],2)
    def test_nested_builds_and_byte_limit(self):
        with self.session() as state,patch.object(cache,'MAX_CACHE',400):
            def build():
                for i in range(12):self.put(str(i))
                return b'outer'
            self.assertEqual(cache.bytes_result('graphics','outer',build),b'outer')
            files=list(state['root'].glob('*.bin'))
            self.assertEqual(set(state['inventory']),{p.name for p in files})
            self.assertLessEqual(sum(p.stat().st_size for p in files),400)
    def test_memory_images_are_owned_bounded_and_validate_all_inputs(self):
        palette=list(range(256));data=png.encode(16,16,bytes(range(256)),palette)
        expected=png.decode(data,palette)
        with cache.session(self.root,'test',tool,source_mod.locked,memory_images=True) as state:
            result=png.decode(data,palette);result['width']=1
            with patch.object(png,'_decode',side_effect=AssertionError('decoded twice')):
                self.assertEqual(png.decode(data,palette),expected)
            with self.assertRaises(ValueError):png.decode(data,list(reversed(palette)))
            with self.assertRaises(ValueError):png.decode(data[:-1],palette)
            with patch.object(cache,'MAX_IMAGE_ENTRIES',2),patch.object(cache,'MAX_IMAGE_MEMORY',2200):
                for i in range(8):
                    png.decode(png.encode(16,16,bytes([i])*256,palette),palette)
                    self.assertLessEqual(len(state['images']),2)
                    self.assertLessEqual(state['image_bytes'],2200)
            self.assertFalse(state['root'].exists())
        with cache.session(self.root,'test',tool,source_mod.locked,memory_images=True) as state:
            png.decode(data,palette);self.assertEqual(state['imageMisses'],1)
    def test_memory_zip_matches_legacy_disk_bytes(self):
        for entries in ({},{'z.bin':bytes(range(256))*512,'a.txt':b'hello','folder/empty':b''}):
            target=self.root/'reference.zip'
            with zipfile.ZipFile(target,'w',compression=zipfile.ZIP_STORED) as archive:
                for path,data in sorted(entries.items()):
                    info=zipfile.ZipInfo(path,(1980,1,1,0,0,0));info.external_attr=0o100644<<16
                    archive.writestr(info,data)
            self.assertEqual(tool.zip_bytes(entries),target.read_bytes())


if __name__=='__main__':unittest.main()
