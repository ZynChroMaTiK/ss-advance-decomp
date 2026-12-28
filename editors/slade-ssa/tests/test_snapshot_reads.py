import sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import package_resolver,ssa_tool as tool
from frozen_files import FrozenPath


class SnapshotReadTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup);self.root=Path(tmp.name)
        (self.root/'mod.json').write_bytes(b'{}');self.payload=self.root/'notes.txt';self.payload.write_bytes(b'hello')
    def snapshot(self):return package_resolver.snapshot(self.root,FrozenPath({}),tool,materialize=False)
    def test_small_reads_are_sized_and_keep_all_bytes(self):
        original=Path.open;sizes=[]
        class Reader:
            def __init__(self,stream):self.stream=stream
            def __enter__(self):return self
            def __exit__(self,*args):self.stream.close()
            def read(self,size):sizes.append(size);return self.stream.read(size)
        with patch.object(Path,'open',lambda path,*a,**kw:Reader(original(path,*a,**kw))):files=self.snapshot()
        self.assertEqual(files,{'mod.json':b'{}','notes.txt':b'hello'});self.assertEqual(sorted(sizes),[3,6])
    def test_growth_and_truncation_between_stat_and_open_are_rejected(self):
        original=Path.open
        for changed in (b'x',b'expanded'):
            self.payload.write_bytes(b'hello')
            def opening(path,*args,**kwargs):
                if path==self.payload:
                    with original(path,'wb') as stream:stream.write(changed)
                return original(path,*args,**kwargs)
            with patch.object(Path,'open',opening),self.assertRaisesRegex(ValueError,'changed while reading'):self.snapshot()
    def test_oversized_source_still_rejected_before_open(self):
        original=Path.open;opened=[]
        def opening(path,*args,**kwargs):opened.append(path);return original(path,*args,**kwargs)
        with patch.object(tool,'MAX_FILE',4),patch.object(Path,'open',opening),self.assertRaisesRegex(ValueError,'too large'):self.snapshot()
        self.assertNotIn(self.payload,opened)


if __name__=='__main__':unittest.main()
