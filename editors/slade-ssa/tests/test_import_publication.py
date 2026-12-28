"""Windows sharing races must not overwrite an import destination or loop forever."""
import os,sys,tempfile,unittest
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool

class ImportPublication(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory();self.addCleanup(tmp.cleanup)
        self.stage=Path(tmp.name)/'stage';self.target=Path(tmp.name)/'target'
        self.stage.mkdir();(self.stage/'data').write_bytes(b'validated')
    def sharing_error(self):
        error=PermissionError('simulated sharing conflict');error.winerror=32;return error
    def test_transient_sharing_failure_retries_atomic_rename(self):
        rename=os.rename;calls=[]
        def publish(a,b):
            calls.append((a,b))
            if len(calls)==1:raise self.sharing_error()
            rename(a,b)
        with patch.object(tool.os,'rename',side_effect=publish),patch('time.sleep') as sleep:
            tool.publish_import(self.stage,self.target)
        self.assertEqual(len(calls),2);sleep.assert_called_once_with(.05)
        self.assertFalse(self.stage.exists());self.assertEqual((self.target/'data').read_bytes(),b'validated')
    def test_retry_exhaustion_preserves_stage(self):
        with patch.object(tool.os,'rename',side_effect=self.sharing_error()) as rename,patch('time.sleep') as sleep:
            with self.assertRaises(PermissionError):tool.publish_import(self.stage,self.target)
        self.assertEqual(rename.call_count,5);self.assertEqual(sleep.call_count,4)
        self.assertTrue(self.stage.exists());self.assertFalse(self.target.exists())
    def test_concurrent_destination_and_unrelated_errors_not_overwritten(self):
        def conflict(a,b):
            b.mkdir();(b/'user').write_bytes(b'keep');raise self.sharing_error()
        with patch.object(tool.os,'rename',side_effect=conflict) as rename,patch('time.sleep'):
            with self.assertRaisesRegex(ValueError,'destination changed'):tool.publish_import(self.stage,self.target)
        self.assertEqual(rename.call_count,1);self.assertEqual((self.target/'user').read_bytes(),b'keep')
        with patch.object(tool.os,'rename',side_effect=PermissionError('ordinary denial')) as rename,patch('time.sleep') as sleep:
            with self.assertRaises(PermissionError):tool.publish_import(self.stage,self.target.parent/'other')
        self.assertEqual(rename.call_count,1);sleep.assert_not_called()

if __name__=='__main__':unittest.main()
