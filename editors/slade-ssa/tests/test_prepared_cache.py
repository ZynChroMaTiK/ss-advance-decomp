import concurrent.futures
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import prepared_cache as cache
import source_mod
import ssa_tool as tool
from campaign_fixtures import campaign
from texture_fixtures import ROM


class PreparedCacheTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.work=Path(tmp.name)
        self.root=self.work/'cache';self.now=time.time()
        self.birth=cache.process_token(os.getpid());self.assertIsInstance(self.birth,str)

    def generation(self,n=1,age=100):
        path=cache.register(self.root,'fixture',f'{n:064x}',os.getpid(),tool,source_mod.locked)
        (path/'content.bin').write_bytes(b'prepared bytes')
        os.utime(path/'owner.json',(self.now-age,self.now-age))
        return path

    def prune(self,**kwargs):return cache.prune(self.root,tool,source_mod.locked,now=self.now,**kwargs)

    def test_live_reader_and_unknown_process_protect_over_budget(self):
        path=self.generation(age=cache.MAX_AGE+1)
        for token in (self.birth,None):
            with patch.object(cache,'process_token',return_value=token),patch.object(cache,'MAX_BYTES',0):
                result=self.prune();self.assertEqual(result['pinned'],1);self.assertTrue(path.is_dir())

    def test_exited_reader_and_reused_pid_retire(self):
        for n,token in enumerate((False,'win-0000000000000000' if os.name=='nt' else 'linux-'+'0'*36+'-0'),1):
            path=self.generation(n,cache.MAX_AGE+1)
            with patch.object(cache,'process_token',return_value=token):
                result=self.prune();self.assertEqual(result['generations'],1);self.assertGreater(result['bytes'],0)
            self.assertFalse(path.exists())

    def test_limits_lru_grace_and_keep(self):
        oldest=self.generation(1,400);newer=self.generation(2,300);fresh=self.generation(3,0)
        with patch.object(cache,'process_token',return_value=False),patch.object(cache,'MAX_GENERATIONS',2):
            self.assertEqual(self.prune()['generations'],1);self.assertFalse(oldest.exists())
        with patch.object(cache,'process_token',return_value=False),patch.object(cache,'MAX_BYTES',0):
            self.assertEqual(self.prune(keep=newer)['generations'],0)
            self.assertEqual(self.prune()['generations'],1)
        self.assertTrue(fresh.exists())

    def test_legacy_and_unknown_files_preserved(self):
        legacy=self.root/'fixture'/'old';legacy.mkdir(parents=True);(legacy/'content.bin').write_bytes(b'old reader')
        path=self.generation(age=cache.MAX_AGE+1);(path/'notes.txt').write_bytes(b'user notes')
        with patch.object(cache,'process_token',return_value=False):
            self.assertEqual(self.prune()['preserved'],1)
        self.assertEqual((legacy/'content.bin').read_bytes(),b'old reader');self.assertTrue(path.is_dir())

    def test_foreign_root_and_generation_not_adopted(self):
        root=self.root/'.prepared-v2';root.mkdir(parents=True);(root/'notes').write_bytes(b'mine')
        with self.assertRaises(ValueError):self.generation()
        self.assertEqual((root/'notes').read_bytes(),b'mine');(root/'notes').unlink()
        self.generation();foreign=root/'fixture'/f'{2:064x}';foreign.mkdir();(foreign/'content.bin').write_bytes(b'mine')
        with self.assertRaises(ValueError):self.generation(2)
        self.assertEqual((foreign/'content.bin').read_bytes(),b'mine')
        (root/'owner').write_bytes(b'x'*4096)
        with self.assertRaises(ValueError):self.prune()

    def test_bad_lease_marker_and_oversized_metadata_preserved(self):
        path=self.generation(age=cache.MAX_AGE+1);lease=path/f'lease-{os.getpid()}.json'
        original=lease.read_bytes()
        for data in (b'{}',b'not json',b'x'*1025,tool.dump(dict(json.loads(original),birth='bad'))):
            lease.write_bytes(data)
            with patch.object(cache,'process_token',return_value=False):self.assertEqual(self.prune()['preserved'],1)
        lease.write_bytes(original);(path/'owner.json').write_bytes(b'{}')
        with patch.object(cache,'process_token',return_value=False):self.assertEqual(self.prune()['preserved'],1)

    def test_foreign_platform_lease_is_unverifiable(self):
        path=self.generation(age=cache.MAX_AGE+1);lease=path/f'lease-{os.getpid()}.json';value=tool.read_json(lease)
        value['birth']='linux-'+'0'*36+'-1' if os.name=='nt' else 'win-'+'0'*16
        lease.write_bytes(tool.dump(value))
        with patch.object(cache,'process_token',return_value=False):self.assertEqual(self.prune()['pinned'],1)

    def test_bounded_scan_does_not_partially_delete(self):
        path=self.generation(age=cache.MAX_AGE+1)
        with patch.object(cache,'MAX_SCAN',1),patch.object(cache,'process_token',return_value=False):
            self.assertEqual(self.prune()['generations'],0);self.assertTrue(path.exists())

    def test_dead_lease_churn_is_bounded(self):
        path=self.generation()
        for pid in range(100000,100126):
            (path/f'lease-{pid}.json').write_bytes(tool.dump({'format':'ssa.cache-lease','version':1,'pid':pid,'birth':self.birth}))
        with patch.object(cache,'process_token',side_effect=lambda pid:self.birth if pid==os.getpid() else False):self.generation()
        self.assertEqual(len(list(path.glob('lease-*.json'))),1)

    def test_symlink_generation_and_linked_entry_preserved(self):
        path=self.generation(age=cache.MAX_AGE+1);outside=self.work/'outside';outside.write_bytes(b'user data')
        try:(path/'linked').symlink_to(outside)
        except OSError:self.skipTest('symlink creation unavailable')
        with patch.object(cache,'process_token',return_value=False):self.assertEqual(self.prune()['preserved'],1)
        (path/'linked').unlink();link=path.parent/f'{2:064x}';link.symlink_to(path,target_is_directory=True)
        with patch.object(cache,'process_token',return_value=False):
            self.prune(keep=path);self.assertTrue(link.is_symlink());self.assertTrue(path.exists())
        self.assertEqual(outside.read_bytes(),b'user data')

    def test_interrupted_deletion_is_recoverable_and_marker_last(self):
        path=self.generation(age=cache.MAX_AGE+1);original=Path.unlink
        def fail(target,*args,**kwargs):
            if target.name.startswith('lease-'):raise OSError('injected sharing violation')
            return original(target,*args,**kwargs)
        with patch.object(cache,'process_token',return_value=False),patch.object(Path,'unlink',fail):
            self.assertEqual(self.prune()['preserved'],1);self.assertTrue((path/'owner.json').exists())
        with patch.object(cache,'process_token',return_value=False):self.assertEqual(self.prune()['generations'],1)

    @unittest.skipUnless(os.name=='nt','Windows junction regression')
    def test_windows_junctions_preserve_targets(self):
        import _winapi
        path=self.generation(age=cache.MAX_AGE+1);outside=self.work/'outside';outside.mkdir()
        sentinel=outside/'content.bin';sentinel.write_bytes(b'foreign data')
        for link in (path/'foreign',path.parent/f'{2:064x}',self.root/'.prepared-v2'/'foreign'):
            _winapi.CreateJunction(str(outside),str(link))
            try:
                self.assertTrue(link.lstat().st_file_attributes&0x400)
                with patch.object(cache,'process_token',return_value=False):self.prune(keep=path)
                self.assertEqual(sentinel.read_bytes(),b'foreign data')
                with self.assertRaises(ValueError):cache.plain(link)
            finally:
                # Remove this exact junction only, never traverse its target.
                self.assertTrue(link.parent.resolve().is_relative_to(self.work.resolve()))
                link.rmdir()

    def test_changed_inventory_is_preserved(self):
        path=self.generation(age=cache.MAX_AGE+1);original=cache.inventory;calls=0
        def changed(*args):
            nonlocal calls
            calls+=1
            if calls==2:(path/'notes.txt').write_bytes(b'concurrent user edit')
            return original(*args)
        with patch.object(cache,'process_token',return_value=False),patch.object(cache,'inventory',side_effect=changed):
            self.assertEqual(self.prune()['preserved'],1);self.assertTrue((path/'content.bin').exists())

    def test_real_child_exit_and_compiler_pin(self):
        child=subprocess.Popen([sys.executable,'-c','import sys;sys.stdin.read()'],stdin=subprocess.PIPE)
        try:
            birth=cache.process_token(child.pid);self.assertIsInstance(birth,str)
            path=cache.register(self.root,'fixture',f'{1:064x}',child.pid,tool,source_mod.locked)
            child.communicate(b'',timeout=10);self.assertIs(cache.process_token(child.pid),False)
            os.utime(path/'owner.json',(self.now-cache.MAX_AGE-1,)*2)
            self.assertEqual(self.prune()['pinned'],1) # compiler still alive
            (path/f'lease-{os.getpid()}.json').unlink()
            self.assertEqual(self.prune()['generations'],1)
        finally:
            if child.poll() is None:child.kill();child.communicate(timeout=10)

    def test_concurrent_registration_and_cleanup(self):
        path=self.generation(age=cache.MAX_AGE+1)
        def action(i):
            if i%2:return cache.register(self.root,'fixture',f'{1:064x}',os.getpid(),tool,source_mod.locked)
            return self.prune()
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(action,range(20)))
        self.assertTrue(path.exists());self.assertEqual((path/'content.bin').read_bytes(),b'prepared bytes')


class ManagedSourceTests(unittest.TestCase):
    def test_source_cli_handoff_warm_hits_and_legacy_separation(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);source=root/'source';campaign(source);prepared=root/'cache'
            legacy=source_mod.prepare(source,ROM,prepared)
            stale=cache.register(prepared,'unused','a'*64,os.getpid(),tool,source_mod.locked)
            (stale/f'lease-{os.getpid()}.json').unlink()
            os.utime(stale/'owner.json',(time.time()-cache.MAX_AGE-1,)*2)
            result=source_mod.prepare(source,ROM,prepared,lease_pid=os.getpid())
            self.assertEqual(result['cleanup']['generations'],1);self.assertFalse(stale.exists())
            self.assertEqual(result['key'],legacy['key']);self.assertNotEqual(result['path'],legacy['path'])
            path=Path(result['path']);expected=path.read_bytes();stamp=path.stat().st_mtime_ns
            receipt=root/'receipt'
            done=subprocess.run([sys.executable,str(Path(source_mod.__file__)),str(source),'--rom',str(ROM),
                                 '--cache-dir',str(prepared),'--lease-pid',str(os.getpid()),'--receipt',str(receipt)],
                                capture_output=True,text=True,timeout=60)
            self.assertEqual(done.returncode,0,done.stderr);self.assertIn('reused',done.stdout)
            self.assertEqual(receipt.read_bytes()[16:].decode('utf-16-le').rstrip('\0'),str(path))
            self.assertEqual(path.read_bytes(),expected);self.assertEqual(path.stat().st_mtime_ns,stamp)
            future=time.time()+cache.MAX_AGE+1
            self.assertEqual(cache.prune(prepared,tool,source_mod.locked,now=future)['pinned'],1)
            with patch.object(cache,'process_token',return_value=False):
                self.assertEqual(cache.prune(prepared,tool,source_mod.locked,now=future)['generations'],1)
            self.assertTrue(Path(legacy['path']).exists())


if __name__=='__main__':unittest.main()
