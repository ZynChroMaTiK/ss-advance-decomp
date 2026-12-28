"""Original SFX mappings in the private co-op export, without a new asset schema."""
import struct,tempfile,unittest,zipfile
from pathlib import Path
from unittest.mock import patch
from test_coop_compiler import fixture
from test_sounds import wav
import coop_compiler,sound_compiler,ssa_tool as tool,sprite_editor

class CoopSoundReplacementTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup)
        self.work=Path(self.tmp.name);self.root=self.work/'source';self.plan=fixture(self.root,2)
        tool.add(self.root,'sound','replacement')
        self.path=self.root/'definitions/sound/replacement.sound.json'
        self.sound=tool.read_json(self.path)
        self.sound.update(sample='sounds/replacement.wav',loop=False,spatial='mono',voiceLimit=32,gain=0.75)
        self.path.write_bytes(tool.dump(self.sound));tool.write_atomic(self.root/self.sound['sample'],wav())
    def compile(self):return coop_compiler.compile_plan(self.root,self.plan['campaign'],self.plan,tool)
    def mapping(self):
        m=tool.manifest(self.root);m['sounds']={f'sound/{i:03}':'campaign:sound/replacement' for i in range(110)}
        (self.root/'mod.json').write_bytes(tool.dump(m));return m
    def test_export_ownership_determinism_and_legacy_bytes(self):
        legacy=self.compile();self.mapping();before=sprite_editor.source_files(self.root);entries=self.compile()
        self.assertEqual(list(entries),['campaign.zip','spawns.bin','original-sounds.bin'])
        self.assertEqual({k:entries[k] for k in legacy},legacy)
        self.assertEqual(entries['original-sounds.bin'],sound_compiler.original(self.root,tool))
        self.assertEqual(struct.unpack_from('<I',entries['original-sounds.bin'],8)[0],110)
        plan=self.work/'plan.json';plan.write_bytes(tool.dump(self.plan));gro=self.work/'source.gro';tool.pack(self.root,gro)
        folder=self.work/'folder.zip';packed=self.work/'packed.zip'
        coop_compiler.export(self.root,self.plan['campaign'],plan,folder,tool)
        coop_compiler.export(gro,self.plan['campaign'],plan,packed,tool)
        self.assertEqual(folder.read_bytes(),packed.read_bytes());self.assertEqual(folder.read_bytes(),tool.zip_bytes(entries))
        with zipfile.ZipFile(folder) as z:self.assertEqual(z.namelist(),['campaign.zip','original-sounds.bin','spawns.bin'])
        self.assertEqual(before,sprite_editor.source_files(self.root));self.assertEqual(before,sprite_editor.source_files(gro))
    def test_native_policy_and_output_preservation(self):
        self.mapping();compiled=self.compile();plan=self.work/'plan.json';plan.write_bytes(tool.dump(self.plan))
        output=self.work/'out.zip';output.write_bytes(b'existing output')
        # Cache the unchanged campaign compiler result to isolate SFX validation.
        with patch.object(coop_compiler.campaign_compiler,'compile_campaign',return_value={'fixture':b'x'}):
            for change in ({'loop':True},{'spatial':'none'},{'gain':5},{'voiceLimit':33}):
                self.path.write_bytes(tool.dump(dict(self.sound,**change)))
                with self.assertRaises(ValueError):coop_compiler.export(self.root,self.plan['campaign'],plan,output,tool)
                self.assertEqual(output.read_bytes(),b'existing output')
        self.path.write_bytes(tool.dump(self.sound));self.assertIn('original-sounds.bin',compiled)
    def test_other_root_replacements_remain_excluded(self):
        manifest=self.mapping()
        for key in ('dependencies','overrides','graphics'):
            with patch.object(tool,'manifest',return_value=dict(manifest,**{key:{'fixture':'fixture'}})):
                with self.assertRaisesRegex(ValueError,'standalone campaign'):self.compile()

if __name__=='__main__':unittest.main()
