import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'backend'))
import ssa_tool as tool
from campaign_fixtures import campaign
from link_fixtures import linked

ROOT=Path(__file__).resolve().parents[3]
spec=importlib.util.spec_from_file_location('play_mod',ROOT/'scripts/play-mod.py')
play=importlib.util.module_from_spec(spec);spec.loader.exec_module(play)

class PlayModTests(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory();self.addCleanup(temp.cleanup);self.work=Path(temp.name)
        self.source=self.work/'project with spaces';self.id=campaign(self.source)
        self.output=self.work/'test session';self.output.mkdir();self.rom=ROOT/'orig/SSA.gba'
        cache=patch.object(play.source_mod,'default_cache',return_value=self.work/'cache');cache.start();self.addCleanup(cache.stop)
    def test_auto_campaign_and_saved_source_preserved(self):
        before={p.relative_to(self.source):p.read_bytes() for p in self.source.rglob('*') if p.is_file()}
        args=play.prepare(self.source,self.output,self.rom)
        self.assertIn('--campaign-new',args);self.assertEqual(Path(args[1]),self.source.resolve())
        self.assertEqual(before,{p.relative_to(self.source):p.read_bytes() for p in self.source.rglob('*') if p.is_file()})
    def test_packed_source_and_profile(self):
        packed=self.work/'project.ssaproj';tool.pack(self.source,packed)
        play.prepare(packed,self.output,self.rom)
        directory=self.work/'linked';directory.mkdir();profile=linked(directory)
        play.prepare(profile,self.output,self.rom)
    def test_ambiguous_campaign_requires_choice(self):
        tool.add(self.source,'campaign','other')
        manifest=tool.manifest(self.source)
        other=tool.read_json(tool.safe_path(self.source,manifest['assets'][self.id]))
        other['id']='campaign:campaign/other'
        tool.safe_path(self.source,manifest['assets'][other['id']]).write_bytes(tool.dump(other))
        with self.assertRaisesRegex(ValueError,'--campaign-id'):play.prepare(self.source,self.output,self.rom)
        play.prepare(self.source,self.output,self.rom,self.id)
        with self.assertRaisesRegex(ValueError,'--level'):play.prepare(self.source,self.output,self.rom,self.id,0)
    def test_launch_arguments_and_cleanup(self):
        game=self.work/'game.exe';game.write_bytes(b'placeholder')
        with patch.object(play.subprocess,'run') as run:
            run.return_value.returncode=7
            def inspect(argv,**kwargs):
                self.assertEqual(Path(argv[3]),self.source.resolve());self.assertEqual(argv[:2],[str(game),str(self.rom)])
                self.assertNotEqual(kwargs['cwd'],self.source);self.assertNotIn('shell',kwargs)
                return type('Result',(),{'returncode':7})()
            run.side_effect=inspect
            self.assertEqual(play.main([str(self.source),'--game',str(game),'--smoke-frames','2']),7)
            self.assertTrue(Path(run.call_args.args[0][3]).exists())
            self.assertFalse(run.call_args.kwargs['cwd'].exists())
    def test_invalid_project_never_launches(self):
        game=self.work/'game.exe';game.write_bytes(b'placeholder')
        (self.source/'mod.json').write_text('{}')
        with patch.object(play.subprocess,'run') as run:
            self.assertEqual(play.main([str(self.source),'--game',str(game)]),1);run.assert_not_called()
    def test_reload_retains_campaign_and_cache(self):
        args=play.prepare(self.source,self.output,self.rom,self.id,cache=self.work/'explicit cache')
        self.assertEqual(args[args.index('--mod-campaign')+1],self.id)
        self.assertEqual(Path(args[args.index('--cache-dir')+1]),(self.work/'explicit cache').resolve())

if __name__=='__main__':unittest.main()
