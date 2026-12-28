import sys,unittest,tempfile,itertools,struct
from pathlib import Path
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import loading_progress as progress,mod_browser,source_mod,ssa_tool as tool
from campaign_fixtures import campaign
from texture_fixtures import ROM


class LoadingProgressTests(unittest.TestCase):
    def test_nested_work_ranges_and_no_clock_based_advancement(self):
        seen=[]
        with progress.scope(work=lambda *v:seen.append(v)),patch.object(progress.time,'monotonic',side_effect=itertools.count()):
            with progress.stage(1000,9000):
                with progress.stage(0,2500):
                    progress.report('Checking images',0,10)
                    progress.report('Checking images',5,10)
                    progress.report('Checking images',10,10)
                with progress.stage(2500,10000):
                    progress.report('Compiling graphics',5,10)
                    progress.report('Compiling graphics',5,10) # Time passing alone earns no work.
                    progress.report('Compiling graphics',10,10)
            progress.report('Saving prepared content',start=9000)
        self.assertEqual([v[1] for v in seen],[1000,2000,3000,6000,9000,9000])
    def test_failed_stage_does_not_claim_completion_and_scope_restores(self):
        seen=[]
        with progress.scope(work=lambda *v:seen.append(v)):
            with self.assertRaises(ValueError),progress.stage(0,9000):
                progress.report('Compiling',1,3)
                raise ValueError('bad content')
            with progress.scope(work=lambda *v:(_ for _ in ()).throw(OSError())):
                progress.report('Optional unavailable status')
            progress.report('Recovered',start=4000)
        self.assertEqual([v[1] for v in seen],[3000,4000])
    def test_structured_counts_are_throttled_and_never_rewind(self):
        seen=[]
        with progress.scope(work=lambda *v:seen.append(v)),patch.object(progress.time,'monotonic',return_value=10):
            for i in range(1001):progress.report('Images',i,1000,end=5000)
            progress.report('Next phase',start=5000)
            progress.report('Repeated validation',start=0)
        self.assertEqual([v[1] for v in seen],[0,5000,5000,5000])
    def test_packet_is_bounded_and_distinct_from_legacy_formats(self):
        packet=mod_browser.progress_packet(1,2,'Title','Checking images 5/10',5000)
        self.assertEqual(len(packet),148);self.assertEqual(packet[:8],b'SSAPRG03')
        self.assertEqual(struct.unpack_from('<II',packet,8),(1,2))
        self.assertEqual(struct.unpack_from('<I',packet,144),(5000,))
        self.assertEqual(mod_browser.progress_packet(0,0,'Empty')[144:],bytes(4))
        for args in [(0,1,-1),(0,1,10001),(2,2,1),(0,0,1),(2,1,0),(0,33,0)]:
            with self.assertRaises(ValueError):mod_browser.progress_packet(args[0],args[1],'x',fraction=args[2])
    def test_throttles_counts_but_keeps_phase_changes_and_completion(self):
        seen=[]
        with progress.scope(seen.append),patch.object(progress.time,'monotonic',return_value=10):
            for i in range(1001):progress.report('Checking images',i,1000)
            progress.report('Saving prepared content')
        self.assertEqual(seen,['Checking images 0/1000','Checking images 1000/1000','Saving prepared content'])
    def test_scopes_restore_and_optional_io_failure_does_not_abort(self):
        seen=[]
        with progress.scope(seen.append):
            with progress.scope(lambda _: (_ for _ in ()).throw(OSError())):progress.report('Checking images')
            progress.report('Restored')
        progress.report('Outside scope');self.assertEqual(seen,['Restored'])
    def test_counts_continue_after_interval(self):
        seen=[]
        with progress.scope(seen.append),patch.object(progress.time,'monotonic',side_effect=[1,1.1,1.3]):
            for i in range(3):progress.report('Compiling graphics',i,10)
        self.assertEqual(seen,['Compiling graphics 0/10','Compiling graphics 2/10'])
    @unittest.skipUnless(ROM.exists(),'local original ROM required')
    def test_multiple_choices_have_separate_ranges_on_cold_and_warm_load(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);mods=root/'mods';mods.mkdir();source=mods/'campaign';campaign(source)
            manifest=tool.manifest(source)
            definition=tool.read_json(source/'definitions/campaign/main.campaign.json')
            definition.update(id='campaign:campaign/second',title='Second campaign')
            manifest['assets'][definition['id']]='campaigns/second.json'
            tool.write_atomic(source/'campaigns/second.json',tool.dump(definition))
            tool.write_atomic(source/'mod.json',tool.dump(manifest))
            for cold in (True,False):
                seen=[]
                receipt=mod_browser.discover(mods,ROM,root/'cache',work=lambda *v:seen.append(v))
                self.assertEqual(struct.unpack_from('<II',receipt,8),(1,2))
                fractions=[v[4] for v in seen]
                self.assertEqual(fractions,sorted(fractions));self.assertEqual(fractions[-1],10000)
                phases=[v[4] for v in seen if v[3]==('Saving prepared content' if cold else 'Using prepared content')]
                self.assertGreaterEqual(len(phases),2)
                self.assertLessEqual(phases[0],5750);self.assertGreater(phases[-1],5750)
                self.assertLess(phases[0],10000)
    @unittest.skipUnless(ROM.exists(),'local original ROM required')
    def test_cold_and_warm_phases_do_not_change_content_or_old_callback(self):
        with tempfile.TemporaryDirectory() as temp:
            root=Path(temp);mods=root/'mods';mods.mkdir();campaign(mods/'campaign')
            details=[];legacy=[];work=[]
            def scan():return mod_browser.discover(mods,ROM,root/'cache',lambda *v:legacy.append(v),details=lambda *v:details.append(v),work=lambda *v:work.append(v))
            cold=scan();captions=[v[3] for v in details]
            self.assertIn('Reading mod files',captions);self.assertIn('Saving prepared content',captions)
            self.assertTrue(any(v.startswith('Checking images ') for v in captions))
            self.assertTrue(any(v.startswith('Compiling maps ') for v in captions))
            fractions=[v[4] for v in work]
            self.assertEqual(fractions,sorted(fractions));self.assertEqual(fractions[-1],10000)
            self.assertGreater(len(set(fractions)),8)
            images=[v[4] for v in work if v[3].startswith('Checking images ')]
            self.assertGreater(len(set(images)),1)
            maps=[v[4] for v in work if v[3].startswith('Compiling maps ')]
            self.assertGreater(len(set(maps)),1)
            package=next((root/'cache').glob('*/*/content.bin')).read_bytes()
            details.clear();work.clear();self.assertEqual(scan(),cold)
            self.assertIn('Using prepared content',[v[3] for v in details])
            self.assertNotIn('Saving prepared content',[v[3] for v in details])
            self.assertEqual(work[-1][4],10000)
            self.assertEqual([v[4] for v in work],sorted(v[4] for v in work))
            self.assertTrue(all(len(v)==3 for v in legacy))
            self.assertEqual(next((root/'cache').glob('*/*/content.bin')).read_bytes(),package)


if __name__=='__main__':unittest.main()
